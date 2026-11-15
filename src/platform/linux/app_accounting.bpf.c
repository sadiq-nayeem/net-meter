// SPDX-License-Identifier: (BSD-2-Clause OR GPL-2.0-only)
// Metadata accounting only: never dereference packet data and never block traffic.
#include <linux/bpf.h>
#include <bpf/bpf_helpers.h>
#include <bpf/bpf_core_read.h>
#include "AppBpfTypes.h"
struct task_struct { struct task_struct *group_leader; unsigned long long start_boottime; } __attribute__((preserve_access_index));
struct { __uint(type, BPF_MAP_TYPE_LRU_HASH); __uint(max_entries, 65536); __type(key, __u64); __type(value, struct nm_owner); } owners SEC(".maps");
struct { __uint(type, BPF_MAP_TYPE_HASH); __uint(max_entries, 8192); __type(key, struct nm_key); __type(value, struct nm_counts); } counts SEC(".maps");
struct { __uint(type, BPF_MAP_TYPE_ARRAY); __uint(max_entries, 1); __type(key, __u32); __type(value, struct nm_config); } config SEC(".maps");
struct { __uint(type, BPF_MAP_TYPE_ARRAY); __uint(max_entries, 1); __type(key, __u32); __type(value, __u64); } losses SEC(".maps");
SEC("cgroup/sock_create") int nm_socket(struct bpf_sock *sk) {
    __u64 cookie = bpf_get_socket_cookie(sk);
    struct task_struct *task = (void *)bpf_get_current_task_btf();
    struct nm_owner owner = {};
    owner.pid = bpf_get_current_pid_tgid() >> 32; owner.uid = bpf_get_current_uid_gid();
    owner.born = BPF_CORE_READ(task, group_leader, start_boottime);
    if (cookie) bpf_map_update_elem(&owners, &cookie, &owner, BPF_ANY);
    return 1;
}
static __always_inline int account(struct __sk_buff *skb, int receive) {
    __u32 zero = 0;
    struct nm_config *cfg = bpf_map_lookup_elem(&config, &zero);
    __u32 index = receive ? skb->ingress_ifindex : skb->ifindex;
    if (!cfg || !cfg->ifindex || index != cfg->ifindex) return 1;
    __u64 cookie = bpf_get_socket_cookie(skb);
    struct nm_owner *owner = bpf_map_lookup_elem(&owners, &cookie);
    struct nm_key key = {}; key.ifindex = index; key.generation = cfg->generation;
    if (owner) { key.pid = owner->pid; key.uid = owner->uid; key.born = owner->born; }
    struct nm_counts *value = bpf_map_lookup_elem(&counts, &key);
    if (!value) {
        struct nm_counts initial = {}; initial.incarnation = bpf_ktime_get_ns();
        bpf_map_update_elem(&counts, &key, &initial, BPF_NOEXIST);
        value = bpf_map_lookup_elem(&counts, &key);
    }
    if (value) {
        if (receive) __sync_fetch_and_add(&value->rx, skb->len);
        else __sync_fetch_and_add(&value->tx, skb->len);
    } else {
        __u64 *lost = bpf_map_lookup_elem(&losses, &zero); if (lost) __sync_fetch_and_add(lost, 1);
    }
    return 1;
}
SEC("cgroup_skb/ingress") int nm_ingress(struct __sk_buff *skb) { return account(skb, 1); }
SEC("cgroup_skb/egress") int nm_egress(struct __sk_buff *skb) { return account(skb, 0); }
char LICENSE[] SEC("license") = "Dual BSD/GPL";
