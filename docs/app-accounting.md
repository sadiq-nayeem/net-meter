# Optional application accounting

Normal interface monitoring remains unprivileged. Applications → Start launches
the same executable in a Qt Core-only helper role; if the OS refuses accounting
permission, Windows UAC or Linux polkit (`pkexec`) requests it. Starting is an
explicit action every run, never an autostart preference. Stop/GUI exit closes the
authenticated local connection and removes the helper's hooks. No installed
service, driver, pinned BPF map, packet capture or payload inspection is used.

The connection has a random 256-bit secret, unique local server, bounded frames
and queues, configuration revisions, per-epoch sequence numbers, and source
monotonic timestamps. The helper obtains the requesting process from the OS pipe
peer rather than trusting a supplied user ID. Other users' processes are grouped
without exposing executable paths. The ordinary GUI never runs elevated. Linux
AppImage elevation launches the outer AppImage so root mounts its own runtime.
Systems without polkit can use normal monitoring and saved history.

Windows uses a private real-time system ETW session with TCP/IP metadata. TDH
decodes event PID, size and local address, not the callback worker PID. Process
creation times protect against PID reuse. Address matching limits accounting to
the selected interface. Ambiguous addresses present on multiple interfaces are excluded rather than aggregated. Administrator / system profiling permission is normally
required. Windows 10/11 are the intended targets.

Linux uses independently written cgroup v2 BPF socket-create and ingress/egress
programs loaded with libbpf CO-RE. They inspect socket identity, chosen interface
index and byte length only, and always permit traffic. Runtime needs cgroup v2,
kernel BTF and BPF/network administration permission (Linux 5.15+ recommended).
Unsupported/locked-down kernels report the actual error. Process birth time is
checked against `/proc` before executable identity is used. Socket creation
identifies new user sockets. Pre-existing sockets, accepted socket clones, shared
sockets and processes exiting before identification can remain unattributed.
These bytes are shown as unattributed rather than guessed. Ownership is socket
ownership, which can differ from the current user of a shared socket.

Both platforms group executables by path hash, bound maps, expose losses and keep
app totals separate from interface totals. Pause/interface changes discard
intervals crossing the boundary. `app-usage.sqlite` uses the schema-1 interval
store; original `history.sqlite` is unchanged. Global history on/off and retention
apply to app history. Clearing each database is separate. Paths stay in the
current-run UI; saved rows contain hashed identity and application name. Earlier
traffic cannot be reconstructed. App/interface/ISP byte scopes differ.

Native tests transfer controlled local TCP/UDP over IPv4/IPv6 and require both
directions plus attribution to the test executable. CI requires collection in its
privileged steps. Normal tests may skip with the explicit permission error.
Actual UAC/polkit, native desktop and VPN validation remain separate hardware
checks; headless tests do not prove those flows.

References: [private system logger configuration](https://learn.microsoft.com/en-us/windows/win32/etw/configuring-and-starting-a-systemtraceprovider-session),
[TCP metadata](https://learn.microsoft.com/en-us/windows/win32/etw/tcpip-sendipv4),
[Linux BPF](https://docs.kernel.org/bpf/), [libbpf](https://github.com/libbpf/libbpf).
