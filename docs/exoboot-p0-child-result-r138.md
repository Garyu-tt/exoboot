# R138 - distinguish hosted execution outcomes

R137 ARM64 callable run 49016986828 completed successfully.
Add structured Linux process exit classification: normal, failed,
memory fault, illegal instruction, arithmetic fault, alarm, other
signal or unknown wait result. Preserve raw exit code or signal.
Retry waitpid only on EINTR. Reset/unblock diagnostic signals and
disable core dumps inside disposable children. The mapped witness
now reports the actual outcome on failure.
Test actual PROT_NONE guard read and alarm, normal/failed exits and
synthetic SIGILL/SIGFPE/SIGTERM. Signal injection does not establish
a hardware exception cause. No CPU exception vectors, privileged
register changes, board recovery, firmware deployment or retry of
blocked installation. Hosted alarm is not a hardware watchdog.
