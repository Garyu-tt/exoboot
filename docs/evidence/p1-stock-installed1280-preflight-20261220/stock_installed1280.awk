# Capacity only, accepted 4 KiB RAM layout with all previous files retained.
# stdin = one sealed, LF-terminated meminfo snapshot. See BUSYBOX.md.
# 0 fits the policy, 3 shortfall, 2 invalid. No physical launch authority.
function invalid(code) {
    failed = 1
    print "stock_installed1280_v1 status=invalid launch_authorized=0 reason=" code
    exit 2
}
function exact(value, expected, code) {
    if (("v" value) != ("v" expected)) invalid(code)
}
function natural(s, limit) {
    return length(s) <= 9 && s ~ /^(0|[1-9][0-9]*)$/ && s + 0 <= limit
}
BEGIN {
    FS = " "; RS = "\n"; ORS = "\n"
    if (ARGC != 1) invalid("stdin_only")
    if (phase != "prestage" && phase != "poststage") invalid("phase")
    if (!natural(snapshot_bytes, 65536) || !natural(snapshot_lines, 256) ||
        snapshot_bytes + 0 < 1 || snapshot_lines + 0 < 1) invalid("snapshot_extent")
    exact(base_bytes, "682305938", "base_size")
    exact(base_blocks, "1332632", "base_residency")
    exact(guest_mib, "1280", "installed_guest")
    exact(cow_cap_mib, "128", "cow_cap")
    exact(backend_mib, "8", "backend")
    exact(startup_runtime_bytes, "293601280", "startup")
    exact(steady_runtime_bytes, "25165824", "steady")
    exact(gpu_shadow_mib, "256", "gpu_shadow")
    exact(host_reserve_mib, "128", "host")
    exact(capture_reserve_mib, "8", "capture")
    exact(evidence_reserve_mib, "16", "evidence")
    exact(mapping_margin_mib, "16", "mapping")
    exact(transfer_reserve_mib, "32", "transfer_reserve")
    if (phase == "prestage") {
        # Sum of all concurrent transfer files rounded separately plus 4 MiB.
        if (!natural(transfer_allocation_bytes, 33554432) ||
            transfer_allocation_bytes + 0 < 4198400 ||
            transfer_allocation_bytes % 4096 != 0) invalid("transfer_allocation")
        transfer_kib = transfer_reserve_mib * 1024
    } else {
        exact(transfer_allocation_bytes, "0", "pending_transfer")
        transfer_kib = 0
    }
    fixed_mib = guest_mib + cow_cap_mib + backend_mib + host_reserve_mib
    fixed_kib = (fixed_mib + capture_reserve_mib + evidence_reserve_mib + mapping_margin_mib) * 1024
    startup_kib = startup_runtime_bytes / 1024
    steady_kib = steady_runtime_bytes / 1024 + gpu_shadow_mib * 1024
    required = fixed_kib + transfer_kib + (startup_kib > steady_kib ? startup_kib : steady_kib)
    if (required != (phase == "prestage" ? 1941504 : 1908736)) invalid("policy")
    nkeys = split("MemTotal MemFree CmaTotal CmaFree SwapTotal SwapFree SwapCached", keys, " ")
    bytes = 0
}
{
    bytes += length($0) + 1
    if (NR > snapshot_lines + 0 || bytes > snapshot_bytes + 0) invalid("excess_input")
    # Validate the full grammar, including irrelevant cache/available rows.
    if ($0 !~ /^[A-Za-z][A-Za-z0-9_()]*:[ \t]+(0|[1-9][0-9]*)([ \t]+kB)?$/ ||
        length($2) > 15) invalid("meminfo_syntax")
    key = substr($1, 1, length($1) - 1)
    count_only = (key ~ /^HugePages_(Total|Free|Rsvd|Surp)$/)
    if (NF != (count_only ? 2 : 3)) invalid("meminfo_units")
    if (seen[tolower(key)]++) invalid("duplicate_field")
    present[key] = 1
    mem[key] = $2 + 0
}
END {
    if (failed) exit 2
    # BusyBox awk can split at NUL. Require both exact wc -l and wc -c.
    if (NR != snapshot_lines + 0 || bytes != snapshot_bytes + 0) invalid("incomplete_input")
    for (i = 1; i <= nkeys; i++) {
        name = keys[i]
        if (!present[name]) invalid("missing_field")
        if (mem[name] > 4194304 || mem[name] % 4) invalid("page_or_range")
    }
    if (mem["SwapTotal"] || mem["SwapFree"] || mem["SwapCached"]) invalid("swap")
    if (!mem["MemTotal"] || !mem["CmaTotal"] || mem["MemFree"] > mem["MemTotal"] ||
        mem["CmaTotal"] > mem["MemTotal"] || mem["CmaFree"] > mem["CmaTotal"] ||
        mem["CmaFree"] > mem["MemFree"]) invalid("impossible_totals")
    free_kib = mem["MemFree"] - mem["CmaFree"]
    if (free_kib > mem["MemTotal"] - mem["CmaTotal"]) invalid("impossible_general")
    margin = free_kib - required
    printf "stock_installed1280_v1 status=%s launch_authorized=0 phase=%s", (margin < 0 ? "refused" : "fits"), phase
    printf " memfree_kib=%d cmafree_kib=%d general_free_kib=%d", mem["MemFree"], mem["CmaFree"], free_kib
    printf " transfer_kib=%d transfer_allocation_bytes=%d", transfer_kib, transfer_allocation_bytes
    printf " required_kib=%d margin_kib=%d\n", required, margin
    exit (margin < 0 ? 3 : 0)
}
