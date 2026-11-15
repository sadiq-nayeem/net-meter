#ifndef NETMETER_APP_BPF_TYPES_H
#define NETMETER_APP_BPF_TYPES_H
struct nm_owner { unsigned int pid; unsigned int uid; unsigned long long born; };
struct nm_config { unsigned int ifindex; unsigned int generation; };
struct nm_key { unsigned long long born; unsigned int pid, uid, ifindex, generation; };
struct nm_counts { unsigned long long rx, tx; unsigned long long incarnation; };
#endif
