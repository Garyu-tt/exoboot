# Read-only memory-capacity predicate for the accepted 4 KiB-page RAM host.
# Run with the existing BusyBox awk and a fresh /proc/meminfo read. All policy
# inputs are explicit -v values; this tool does not launch or allocate anything.
# See native-memory-admission.md for input provenance and staging accounting.

function integer(s, positive) {
    return s ~ /^(0|[1-9][0-9]*)$/ && length(s) <= 12 && (!positive || s + 0 > 0)
}
function fail(reason) {
    print "{\"schema\":\"p1-native-memory-admission-v1\",\"status\":\"invalid\",\"reason\":\"" reason "\"}"
    invalid = 1
    exit 2
}
function number(name, n, comma) {
    printf "  \"%s\": %.0f%s\n", name, n, comma ? "," : ""
}
BEGIN {
    mib = 1048576
    page = 4096
    if (phase != "prestage" && phase != "poststage") fail("bad_phase")
    if (!integer(base_bytes, 1) || base_bytes + 0 > 17179869184) fail("bad_base_bytes")
    if (!integer(base_resident_bytes, 0)) fail("missing_or_bad_base_resident_bytes")
    if (!integer(guest_mib, 1) || (guest_mib != "1536" && guest_mib != "3072")) fail("unsupported_profile16_guest_mib")
    if (!integer(cow_cap_mib, 1) || cow_cap_mib + 0 > 1024) fail("bad_cow_cap_mib")
    if (!integer(backend_mib, 1) || backend_mib + 0 > 4096) fail("bad_backend_mib")
    if (!integer(startup_runtime_bytes, 0) || startup_runtime_bytes + 0 > 17179869184) fail("bad_startup_runtime_bytes")
    if (!integer(steady_runtime_bytes, 0) || steady_runtime_bytes + 0 > 17179869184) fail("bad_steady_runtime_bytes")
    if (!integer(gpu_shadow_mib, 0) || gpu_shadow_mib + 0 > 4096) fail("bad_gpu_shadow_mib")
    if (!integer(host_reserve_mib, 1) || host_reserve_mib + 0 > 4096) fail("bad_host_reserve_mib")
    base_rounded = int((base_bytes + page - 1) / page) * page
    if (base_resident_bytes + 0 > base_rounded || base_resident_bytes % page != 0) fail("bad_base_resident_extent")
    if (phase == "prestage" && base_resident_bytes + 0 != 0) fail("prestage_cannot_credit_base")
}
$1 ~ /^(MemFree|MemAvailable|Cached|CmaFree|SwapTotal):$/ {
    key = $1
    sub(/:$/, "", key)
    if (seen[key]++) fail("duplicate_meminfo_field")
    if (NF != 3 || !integer($2, 0) || $3 != "kB") fail("malformed_meminfo_field")
    mem[key] = $2 + 0
}
END {
    if (invalid) exit 2
    if (!seen["MemFree"] || !seen["CmaFree"] || !seen["SwapTotal"]) fail("missing_meminfo_field")
    if (mem["CmaFree"] > mem["MemFree"]) fail("cma_free_exceeds_mem_free")
    # With swap enabled, st_blocks alone does not establish current residency
    # of a tmpfs artifact. This accepted host has no swap; do not broaden that.
    if (mem["SwapTotal"] != 0) fail("swap_requires_a_different_residency_model")

    free_bytes = mem["MemFree"] * 1024
    cma_bytes = mem["CmaFree"] * 1024
    usable = free_bytes - cma_bytes
    base_additional = base_rounded - base_resident_bytes
    fixed = guest_mib * mib + base_additional + cow_cap_mib * mib + backend_mib * mib + host_reserve_mib * mib
    startup = fixed + startup_runtime_bytes
    steady = fixed + steady_runtime_bytes + gpu_shadow_mib * mib
    required = startup > steady ? startup : steady
    remaining = usable - required

    print "{"
    print "  \"schema\": \"p1-native-memory-admission-v1\","
    printf "  \"status\": \"%s\",\n", (remaining >= 0 ? "fits" : "refused")
    printf "  \"reason\": \"%s\",\n", (remaining >= 0 ? "explicit_reserves_fit" : "insufficient_unreserved_mem_free")
    printf "  \"phase\": \"%s\",\n", phase
    print "  \"scope\": \"necessary_memory_capacity_only\","
    number("mem_free_bytes", free_bytes, 1)
    number("cma_free_preserved_bytes", cma_bytes, 1)
    number("general_free_bytes", usable, 1)
    number("cached_or_mem_available_credit_bytes", 0, 1)
    number("base_bytes", base_bytes, 1)
    number("base_page_rounded_bytes", base_rounded, 1)
    number("base_already_resident_bytes", base_resident_bytes, 1)
    number("base_additional_bytes", base_additional, 1)
    number("guest_bytes", guest_mib * mib, 1)
    number("cow_full_cap_including_metadata_bytes", cow_cap_mib * mib, 1)
    number("backend_reserve_bytes", backend_mib * mib, 1)
    number("host_reserve_bytes", host_reserve_mib * mib, 1)
    number("startup_runtime_bytes", startup_runtime_bytes, 1)
    number("steady_runtime_bytes", steady_runtime_bytes, 1)
    number("gpu_shadow_bytes", gpu_shadow_mib * mib, 1)
    number("startup_additional_required_bytes", startup, 1)
    number("steady_additional_required_bytes", steady, 1)
    number("peak_additional_required_bytes", required, 1)
    number("remaining_unreserved_bytes", remaining, 0)
    print "}"
    exit (remaining >= 0 ? 0 : 3)
}
