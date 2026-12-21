# Input is the complete, freshly sealed guest serial prefix.
# A command echo does not have the same complete line as a guest record.
function step(from, to) {
    if (state != from) bad = 1
    state = to
}
BEGIN {
    state = 0
    if (nonce != "ba21abafcf9c488b9c9b3a4bbe0ebf1a") bad = 1
    d = "/run/p1-g02-original-xorg-01"
    q = d "/root/run/g02-x11-01"
    p = " nonce=" nonce " records="
    e = "fefe3f0326dd25d039414c1ab922d3ee"
}
{ sub(/\r+$/, "") }
$0 == "P1GPU-DRIVER-PASS:" e {step(0,1); next}
$0 == "P1GPU-END:" e {step(1,2); next}
$0 == "G02_GUEST_READINESS_BEGIN" p d {step(2,3); next}
$0 == "G02_XORG_HELP_STREAM stream=stdout bytes=0" {step(3,4); next}
$0 == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855  " d "/Xorg-help.stdout" {step(4,5); next}
$0 == "G02_XORG_HELP_STREAM_END stream=stdout" {step(5,6); next}
$0 == "G02_XORG_HELP_STREAM stream=stderr bytes=6666" {step(6,7); next}
$0 == "0efe03b4ce1d1a9c30cee92d07b8c86426b88d3fcb52abeb7ad75423f8a8997b  " d "/Xorg-help.stderr" {step(7,8); next}
$0 == "G02_XORG_HELP_STREAM_END stream=stderr" {step(8,9); next}
$0 == "G02_XORG_HELP_STATUS status=0 timeout_guest_seconds=60" {step(9,10); next}
$0 == "G02_GUEST_READINESS_COMPLETE" p d " server_started=false frame_claimed=false original_root_writable=false" {step(10,11); next}
$0 == "G12_XORG_SEALED" {step(11,12); next}
$0 == "G02_XORG_START_DISPATCHED" p q " ready=false frame_claimed=false" {step(12,13); next}
$0 == "G02_STATUS_BEGIN" {step(13,14); next}
$0 == "G02_STATUS_READY nonce=" nonce {step(14,15); next}
$0 == "G02_STATUS_END" {
    if (state == 14) step(14,13)
    else step(15,16)
    next
}
state == 4 || state == 7 {bad = 1}
index($0, "  " d "/Xorg-help.") && $1 ~ /^[0-9a-f]+$/ {bad = 1}
/^((G02|G12)_[A-Z0-9_]*REFUSED|G02_XMESSAGE_EXIT|(G0[3456789]|G10|G11)_|\/run\/(g0[3456789]|g10|g11)\/|G02_(GUEST_READINESS_|XORG_|STATUS_)|G12_|P1GPU-(DRIVER-PASS|END):)/ {bad = 1}
END {
    ok = (phase == "readiness" && state == 2) ||
         (phase == "xsetup" && state == 11) ||
         (phase == "xorg-start" && state == 12) ||
         (phase == "status" && state == 13) ||
         (phase == "clients" && state == 16)
    exit (bad || !ok)
}
