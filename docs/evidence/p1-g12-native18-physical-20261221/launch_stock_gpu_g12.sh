#!/p0/busybox sh
# G12: original kernel and driver fixture; read-only stock Ubuntu disk;
# native18 binary + byte-identical verified native09 shared libraries.
# No COW, guest network, input forwarding, firmware or SD writes.
# G12 observer_port=26420 nonce=ba21abafcf9c488b9c9b3a4bbe0ebf1a
# G11 boundary_sha256=de94b1418773c68b05ce913cef20229ba86e6facdba50323c33ddd5796f037be closure_sha256=47a313c45b2ce77e9512d8c4874687c6637590fd9d25e4a6d0b6964a6199ddbb
set -u
umask 077
B=/p0/busybox
D=/run/p0/p1-stock-gpu-g12-01
S=$D/sample-g12
PRE=/run/p0/p1-stock-gpu-g04-01/sample-g04
F=/run/p0/p1-stock-gpu-g05-01/sample-g05
U=/run/p0/p1-native13-physical-01
LAST=/run/p0/p1-stock-gpu-g06-01/sample-g06
OLDN=/run/p0/p1-native14-physical-01
LAST7=/run/p0/p1-stock-gpu-g07-01/sample-g07
N15=/run/p0/p1-native15-physical-01
LAST8=/run/p0/p1-stock-gpu-g08-01/sample-g08
N16=/run/p0/p1-native16-physical-01
LAST9=/run/p0/p1-stock-gpu-g09-01/sample-g09
N17=/run/p0/p1-native17-physical-01
LAST10=/run/p0/p1-stock-gpu-g10-01/sample-g10
LAST11=/run/p0/p1-stock-gpu-g11-01/sample-g11
N=/run/p0/p1-native18-physical-01
G=/run/p0/p1-stock-amd64v1-s35-01/runtime
P=/run/p0/p1-a6a743
E=$P/egl
V=$P/virgl
L=$E/lib/ld-linux-aarch64.so.1
R=$N/linux_direct16
K=$P/s30/vmlinuz-6.8.0-151-generic
I=/run/p0/p1-stock-gpu-g02-01/initrd.cpio
BASE=/run/p0/p1-proshka-s31-01/base/ubuntu-desktop.skrz
LEGACY=$P/s30/native-runtime-v1-inputs.sha256
BOOT=6c5e1d11-b4f9-4e8d-8a87-6da2f8c8ebe6
WALL=24000
die() { printf 'G12_REFUSED %s\n' "$1" >&2; exit 2; }
sha() { "$B" sha256sum "$1" | "$B" awk 'NF==2{print $1;n++}END{exit(n!=1)}'; }
val() { "$B" cat "$1"; }
canonical() { [ "$("$B" readlink -f "$1")" = "$1" ]; }
sealed() {
    [ -f "$1" ] && [ ! -L "$1" ] && canonical "$1" &&
    [ "$("$B" stat -c '%u:%s' "$1")" = "0:$2" ] &&
    [ "$(sha "$1")" = "$3" ]
}
private_dir() { [ -d "$1" ] && [ ! -L "$1" ] && canonical "$1" && [ "$("$B" stat -c '%u:%a' "$1")" = 0:700 ]; }
no_guest() {
    for f in /proc/[0-9]*/cmdline; do
        [ -r "$f" ] || continue
        a=$("$B" tr '\000' '\n' < "$f" 2>/dev/null) || { [ ! -d "${f%/cmdline}" ] && continue; return 1; }
        printf '%s\n' "$a" | "$B" grep -Eq '(^|/)(linux_direct16|ld16-fixed-replay[^/]*|ld16-reference[^/]*|linux-replay)$'
        [ "$?" = 1 ] || return 1
    done
}
ram_dir() {
    # Linux tmpfs and ramfs, including the initramfs root.
    case "$("$B" stat -f -c %t "$1")" in
        1021994|01021994|858458f6|ffffffff858458f6) return 0 ;;
        *) return 1 ;;
    esac
}
previous() {
    private_dir "$PRE" &&
    ram_dir "$PRE" &&
    [ "$(val "$PRE/host-boot-id")" = "$BOOT" ] &&
    [ "$(val "$PRE/start.utc")" = 2026-12-20T01:08:26Z ] &&
    [ "$(val "$PRE/end.utc")" = 2026-12-20T03:45:22Z ] &&
    [ "$(val "$PRE/raw-status")" = 3 ] &&
    [ "$(val "$PRE/runner-pid")" = 6359 ] &&
    [ "$(val "$PRE/supervisor-pid")" = 5753 ] &&
    [ "$(val "$PRE/launcher-pid")" = 5753 ] &&
    [ "$(val "$PRE/memory-observer.pid")" = 6366 ] &&
    sealed "$PRE/runner-start.stat" 251 bfd3096129edb6dcfd02145fd507a4b87d7373add3df0f9cb403ae4daba3529e &&
    [ "$("$B" awk '{print $1}' "$PRE/runner-start.stat")" = 6359 ] &&
    [ "$(starttime "$PRE/runner-start.stat")" = 18172235 ] &&
    [ ! -e /proc/6359 ] && [ ! -e /proc/5753 ] && [ ! -e /proc/6366 ] &&
    [ ! -e "$PRE/raw-status.tmp" ] && [ ! -L "$PRE/raw-status.tmp" ] &&
    sealed "$PRE/launcher.sh" 12224 ac424a745d3c9350aa7cdfc0ecddc7bfdcb963176ecb781e15d3e113a7752ba2 &&
    sealed "$PRE/argv.nul" 769 a5f7e9604edf7da0337f592525be16b18132fe9eadecd13bb1beb95331a4241e &&
    sealed "$PRE/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$PRE/end.utc" 21 5856bb3aa620eec3424163bc44ca112d0e5c71436190a35d5eda3661dfa72068 &&
    sealed "$PRE/completion.json" 119 77357bd46b2cc74e471c843ab8ba963b1266eb1e7835c3e3a2d1b3bf01c29842 &&
    sealed "$PRE/serial.log" 71869 05a2f3cefc594d7891c8403c725e53bda207b5daf2406469ed7347034a31728c &&
    sealed "$PRE/runner.log" 4299540 0f979b36d8c38aeac9a20c76cff81c84022e64b8ef06cc1f9a81f901cb65dba7 &&
    sealed "$PRE/memory-samples.tsv" 16703 d850797b43c82181067dd5628e0915295d8a3a020943f3e08cf922aebcc2d7a0
}
refused_g05() {
    private_dir "$F" && ram_dir "$F" && private_dir "$F/supervisor-once" &&
    [ ! -e /proc/17631 ] &&
    sealed "$F/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$F/launcher.sha256" 65 d23fbaf69a8ecddba634065687fef767df1a18baad8997cb95b7ea2fdb69109a &&
    sealed "$F/supervisor-pid" 6 f703921f41e7ae7e20d64fbe8d10688bc62aad4154b4de79150439dae206a5f5 &&
    sealed "$F/launcher-pid" 6 f703921f41e7ae7e20d64fbe8d10688bc62aad4154b4de79150439dae206a5f5 &&
    sealed "$F/launcher.sh" 12872 3237f285b88fe07b9211da9fad7ec4ec286036b30a67db133886d87f54eaad9a &&
    sealed "$F/supervisor.stat" 263 478b82dc4b727fe7f6d3b56fe8966444a3244df58f53e27a670424b69c6400b1 &&
    sealed "$F/supervisor.stderr" 25 dbc5c2756ddd82e347944693b6cbdb8ca8bc82bc20471136aef5ccffd9427cab &&
    sealed "$F/admission.memory" 60 ef3248863b4b01a95aa44057294a847f70a509049af409bb0e39989a99cb03c3 &&
    sealed "$F/final-admission.memory" 62 d731c0f4c4643b98346a73d63cef471b00562c3f0a4d72a63b0d18c784b23aa8 &&
    sealed "$F/final-admission.meminfo" 1417 68b02c40dda7ab3c103f593b8d4000d13345e86ae31629f52a4ef5327a69ed2c &&
    sealed "$F/build-contract" 386 d8543c37c72d2506faa4e9d401bcf377f0735955706540e4167d2ca7373f064d &&
    [ "$(val "$F/supervisor.stderr")" = "G05_REFUSED final_memory" ] || return 1
    for entry in capture-01 argv.nul argv.txt environment.txt limits.txt input start.meminfo start.mounts start.uptime start.utc serial.log runner.log runner-pid runner-start.stat runner.cmdline runner.status memory-observer.pid memory-observer.stderr memory-samples.tsv end.meminfo end.mounts end.uptime end.utc raw-status.tmp raw-status final-inputs.sha256 frame-counters.log completion.json; do
        [ ! -e "$F/$entry" ] && [ ! -L "$F/$entry" ] || return 1
    done
}
closed_g06() {
    private_dir "$LAST" && ram_dir "$LAST" &&
    private_dir "$OLDN" && ram_dir "$OLDN" &&
    sealed "$OLDN/linux_direct16" 668464 ca2745b1bc8d5ed2547d7debea482cfcaa58040c14c1386a5e1b752652b9d1b5 &&
    [ ! -e "$LAST/raw-status.tmp" ] && [ ! -L "$LAST/raw-status.tmp" ] &&
    [ ! -e /proc/20418 ] &&
    [ ! -e /proc/19716 ] &&
    [ ! -e /proc/20425 ] &&
    sealed "$LAST/launcher.sh" 14984 51e85ac407e3d12e1731f211b71b961b9683b9e5f2fa1328277a5dc714f32cb9 &&
    sealed "$LAST/argv.nul" 773 186baaf276595883b63100c54bd0cad92c876f4c1a38c79781482626ba1241d3 &&
    sealed "$LAST/runner-start.stat" 255 de49cf8b9bf259ef48a7a151da9c3ad699a9a6a403163fb3ab2bb98c17fe2757 &&
    sealed "$LAST/completion.json" 119 b2723e58d2b665e4a5991ecab000f2dd4c23fcb277235b0bef83bd4918514ae8 &&
    sealed "$LAST/end.utc" 21 368cfc5f2060acf3f60df823e7b0b78f3aca11dba0fed09a7bb60f1bcc162827 &&
    sealed "$LAST/memory-samples.tsv" 16477 6922a5fe461d7a2c74fe33f6c4d21a4bbee2474a212db1c2c14a5834ec9f130d &&
    sealed "$LAST/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$LAST/runner.log" 4173931 6c4bacda51c3ed10a9f9be07a33a81683f12d79e0a6255b71acdbe21d4f4bb31 &&
    sealed "$LAST/serial.log" 71957 7437dfce9492534113dbc1ad669437a77dfc5e1a4659f082600d5c61a16dc472 &&
    sealed "$LAST/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$LAST/start.utc" 21 3c35fa054e3bdbec3776f4999aa35b5490937ce5aa0b5f4f6f5c4750ced2b220 &&
    sealed "$LAST/runner-pid" 6 dfd73c20d3f99c8e4c3b6340378cf5be579b3ba6ef7b0ac3ac81c8fd5e98950e &&
    sealed "$LAST/launcher-pid" 6 0cba0c0030136bbd0723471e893cf6e0f9363d221b6221d8bbc63c118ab88aae &&
    sealed "$LAST/supervisor-pid" 6 0cba0c0030136bbd0723471e893cf6e0f9363d221b6221d8bbc63c118ab88aae &&
    sealed "$LAST/memory-observer.pid" 6 ffdbf54a6ed9f67c7ef7d6872cc32a5999ea81315b717cf977f32e9a330d92ed &&
    sealed "$LAST/launcher.sha256" 65 2f1b5bff36f4d45eb3a7c384d774ce9df3b01eef6f61db06c05301287f230cd5 &&
    sealed "$LAST/build-contract" 503 2ad9cba5616877bd8220f233e8247be11ad013bae112eb6e082a0ee23e3495c4 &&
    [ "$(starttime "$LAST/runner-start.stat")" = 19505301 ] &&
    [ "$("$B" awk '{print $1, $4}' "$LAST/runner-start.stat")" = "20418 19716" ]
}
closed_g07() {
    private_dir "$LAST7" && ram_dir "$LAST7" &&
    private_dir "$N15" && ram_dir "$N15" &&
    sealed "$N15/linux_direct16" 668464 507489d03991c78d26452307e45125c7698c2d9495db49ffce10e453e20383f9 &&
    [ ! -e "$LAST7/raw-status.tmp" ] && [ ! -L "$LAST7/raw-status.tmp" ] &&
    [ ! -e /proc/32224 ] &&
    [ ! -e /proc/31336 ] &&
    [ ! -e /proc/32231 ] &&
    sealed "$LAST7/launcher.sh" 19425 0e4265d31efd70bbae1c78ffae28b91d5465a3f2a42089c02828a6a3907e6f72 &&
    sealed "$LAST7/argv.nul" 773 5006e1f16284961f3c71bc80396c00c04869c507779041df25f20cf9eb801312 &&
    sealed "$LAST7/runner-start.stat" 255 a477271d8234e8402d311b588effaa22afc451e69c9f283fef15370b7e6d8a7a &&
    sealed "$LAST7/completion.json" 119 04a4cb688b40aa62f5b9ddc0f8500db2353db5e421062df12eac5c569dcf1ebc &&
    sealed "$LAST7/end.utc" 21 12e08ed24944e6c80457267f549c18a9e8738168a713eb422f5509720ed5760a &&
    sealed "$LAST7/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$LAST7/memory-samples.tsv" 18421 60a92c240c538ea4d025b14f4ec1f07059eacf388b135fc34e911570bd3e5e82 &&
    sealed "$LAST7/runner.log" 4659862 87f201407a42ae5820a6517338b275ecc38b86cc1297bc8f1c44430c748145da &&
    sealed "$LAST7/serial.log" 80409 609a63253d8bce96ff5a440e61dfda7f951420fb032b0464baee108a36501df3 &&
    sealed "$LAST7/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$LAST7/start.utc" 21 69c36d7c1180ea5a0168e3cfafc6e58d3b9319c09900d4d6d0ebdbf1ede97fb6 &&
    sealed "$LAST7/runner-pid" 6 e1267f298895173ff1eb376d48eff020ddfb05aacb8f0a3fb9fbcb8976e28ed6 &&
    sealed "$LAST7/launcher-pid" 6 bb2bd4eeccfdcfc2a8140eeb29fdfe08f68a3fc6bfc05c7fcbf3a35bf0bc49aa &&
    sealed "$LAST7/supervisor-pid" 6 bb2bd4eeccfdcfc2a8140eeb29fdfe08f68a3fc6bfc05c7fcbf3a35bf0bc49aa &&
    sealed "$LAST7/memory-observer.pid" 6 ebfe8313fc946f3238ce92304622f67c1c24d83ef1da7d66c4963120c7afbc8e &&
    sealed "$LAST7/launcher.sha256" 65 a9c49504c4f271990e6bf8c7fefb1f6b7be6220dc6c2349c2b9a590a61ab8aca &&
    sealed "$LAST7/build-contract" 544 c3b7f109601d64f39e01f678fbecbb0342175700c3337d03fc33c60e808dd87a &&
    [ "$(starttime "$LAST7/runner-start.stat")" = 21733743 ] &&
    [ "$("$B" awk '{print $1, $4}' "$LAST7/runner-start.stat")" = "32224 31336" ]
}
closed_g08() {
    private_dir "$LAST8" && ram_dir "$LAST8" &&
    private_dir "$N16" && ram_dir "$N16" &&
    sealed "$N16/linux_direct16" 668464 5aae28fdfff8ece7a8df532ff42dfe7629805d976da552807aa1f995d9b23a51 &&
    [ ! -e "$LAST8/raw-status.tmp" ] && [ ! -L "$LAST8/raw-status.tmp" ] &&
    [ ! -e /proc/14339 ] &&
    [ ! -e /proc/13241 ] &&
    [ ! -e /proc/14346 ] &&
    sealed "$LAST8/launcher.sh" 24455 266e9e30b31a1b08133f851a7c0ecb68524bb52809ac1a9826800e86e76a764a &&
    sealed "$LAST8/argv.nul" 773 0878ff285250143f465b0769c119f86311529b3f861525aa93f35ded00e7b2a8 &&
    sealed "$LAST8/runner-start.stat" 258 1b0b2e9742104bf16596572bcd32984ffa11d139cc0e96e60da0e52a4440b6b3 &&
    sealed "$LAST8/completion.json" 119 20a1f67057482317aebb4806f92c5d77596af89db1dac14900d200f2b31c8935 &&
    sealed "$LAST8/end.utc" 21 d2d85efa36db8d87d6501d8bddacb938ab359cf48cc7794159e75a7f1a3d3bf4 &&
    sealed "$LAST8/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$LAST8/memory-samples.tsv" 26737 4efd9b40f8ef758b4c35ee9d0f0431ed2f5028f217274a3aec28bab1339cc6d5 &&
    sealed "$LAST8/runner.log" 6760831 0109664e14bb9554b1b9307e4405cdef1cb9c43efe2ff65ba904db5e5fad93cc &&
    sealed "$LAST8/serial.log" 94076 3bba7c5cbdd75a106d92ae3340bc73ee8d3960b1d643ecf8d67bab248f7db6c8 &&
    sealed "$LAST8/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$LAST8/start.utc" 21 fa9d83af51f1df48b9de58cd4600de2f0a89f6e5ef16be0c1481fb0006bd81af &&
    sealed "$LAST8/runner-pid" 6 dba816a6fd274f9537b1c45ebfab0af5fc3775383f1933d21c576cb494bf0069 &&
    sealed "$LAST8/launcher-pid" 6 6a2549ce215327a1b1bc1d740a06136bf394333ee891da24e32f77bf60533412 &&
    sealed "$LAST8/supervisor-pid" 6 6a2549ce215327a1b1bc1d740a06136bf394333ee891da24e32f77bf60533412 &&
    sealed "$LAST8/memory-observer.pid" 6 4835931e9864ddb799647fd43525923224a4362e581b3d73e40aa6b99d207c48 &&
    sealed "$LAST8/launcher.sha256" 65 27cfd55999fa88080ad3bea2c040d58fb690a2cba9125f44eff461ba4e6b1ab2 &&
    sealed "$LAST8/build-contract" 593 661efbaf6161aa9a47715f8fb1a69df428a6a001ba2736b43215b24237dc741e &&
    [ "$(starttime "$LAST8/runner-start.stat")" = 23058555 ] &&
    [ "$("$B" awk '{print $1, $4}' "$LAST8/runner-start.stat")" = "14339 13241" ]
}
closed_g09() {
    private_dir "$LAST9" && ram_dir "$LAST9" &&
    private_dir "$N17" && ram_dir "$N17" &&
    sealed "$N17/linux_direct16" 668464 9ebe719a70107be986e2eee91edf9c30c4ab38beaea1dabac0bc8c7b0b903a41 &&
    [ ! -e "$LAST9/raw-status.tmp" ] && [ ! -L "$LAST9/raw-status.tmp" ] &&
    [ ! -e /proc/1787 ] &&
    [ ! -e /proc/458 ] &&
    [ ! -e /proc/1794 ] &&
    sealed "$LAST9/launcher.sh" 30038 f29d1b6878dcbeec283fad6b6f62541078f9262f00894f080164f924051beb5b &&
    sealed "$LAST9/argv.nul" 773 bac97dca6cb8c794d19de614dfc645162689d93c29bb37a74ef52d188b313d93 &&
    sealed "$LAST9/runner-start.stat" 248 82f1978939e357e75ad7b889252c17992ee7d26d2f84d9b771ec7bf863154d49 &&
    sealed "$LAST9/completion.json" 119 baf95026d7d539c92103255c37cb04045f107344f05873a10794c8500f461c04 &&
    sealed "$LAST9/end.utc" 21 8f0ff8b4524810cfdcf9043632fddac6e755c930fc3ff00c936132b15063d46f &&
    sealed "$LAST9/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$LAST9/memory-samples.tsv" 25077 a2252367350348e9d6cc75f4c89d4ce8a2fcb122bbde39dfc4adacec97c8a468 &&
    sealed "$LAST9/runner.log" 6660595 93759c6444c01216c006a210804437a225fe27824adb15d7d72f72b705a3b397 &&
    sealed "$LAST9/serial.log" 90949 b2ccc8266d754175284670489db3984401a2ebf633dd5777f54a980264b7ddbf &&
    sealed "$LAST9/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$LAST9/start.utc" 21 1d0b8c588d8cf0efa5cae30af87bc620720ce3f06360ffc3f457dffa622d42af &&
    sealed "$LAST9/runner-pid" 5 b7f9c0660a70cda128ecc9cca3118a0d6b647ade122e81cdeadc9d4cfa16f272 &&
    sealed "$LAST9/launcher-pid" 4 9bea2229d7b87b9ec122b7c1629ce40a3c61220035c0acf119c6aa446c958df6 &&
    sealed "$LAST9/supervisor-pid" 4 9bea2229d7b87b9ec122b7c1629ce40a3c61220035c0acf119c6aa446c958df6 &&
    sealed "$LAST9/memory-observer.pid" 5 4a6000f74881fd78fc9d0c10da8fa227596339f9b32113d6b97ca3b018619fb3 &&
    sealed "$LAST9/launcher.sha256" 65 639703e8fed92fc32c3d2af17449eede29d8dcd5cd2d02072bc8b33559875580 &&
    sealed "$LAST9/build-contract" 646 e7abcbb6ad105f16df8b88764778744beece589a752caaf6638c89c7bd7153fb &&
    [ "$(starttime "$LAST9/runner-start.stat")" = 24785661 ] &&
    [ "$("$B" awk '{print $1, $4}' "$LAST9/runner-start.stat")" = "1787 458" ]
}
closed_g10() {
    private_dir "$LAST10" && ram_dir "$LAST10" &&
    private_dir "$N" && ram_dir "$N" &&
    sealed "$N/linux_direct16" 668432 9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015 &&
    [ ! -e "$LAST10/raw-status.tmp" ] && [ ! -L "$LAST10/raw-status.tmp" ] &&
    [ ! -e /proc/20305 ] &&
    [ ! -e /proc/18722 ] &&
    [ ! -e /proc/20312 ] &&
    sealed "$LAST10/launcher.sh" 36236 7fc6b8e069c3d1e527b14923c21eabb594040efbdc3a306a52cf370a5d417e1d &&
    sealed "$LAST10/argv.nul" 779 e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264 &&
    sealed "$LAST10/runner-start.stat" 258 6e0a16338a050f918c2035d5f618ba395d68b2a47f06127887a1aa810530781d &&
    sealed "$LAST10/completion.json" 119 96226cca26af7aefbb0f7f4a1c24e9193f7bb14bd92a575d5c5cf4d048c2e8ec &&
    sealed "$LAST10/end.utc" 21 f701b47722e4fa969c30c1703eb9e22a8b1046130e05b3a9266199130f369c12 &&
    sealed "$LAST10/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$LAST10/memory-samples.tsv" 38023 7b4c86ba7caf14c7c64df3b15263dfa8cfc56f71c9d9ba85ed1f7f82c035a84d &&
    sealed "$LAST10/runner.log" 9867600 209bf80ace7873cf9d4368fa93ca249fb7ead440096df71fe5ed6373e4194d02 &&
    sealed "$LAST10/serial.log" 82321 60ebaf870b55fe35fd51d57022c587e509c70d904b6a379907677dc00dbfa037 &&
    sealed "$LAST10/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$LAST10/start.utc" 21 d7e5c202c08e1c12407534eb9b7ac931cc4c2142795611f9089c08033c4ba95d &&
    sealed "$LAST10/runner-pid" 6 f647153d78229161e5b31de3e73d6ab4a43c38f4a2d078f42e2a6a4517ec388d &&
    sealed "$LAST10/launcher-pid" 6 cb688a4a24a487490bad7dc43fd47464a82286dbae815320e2665d5c17db00b1 &&
    sealed "$LAST10/supervisor-pid" 6 cb688a4a24a487490bad7dc43fd47464a82286dbae815320e2665d5c17db00b1 &&
    sealed "$LAST10/memory-observer.pid" 6 4457dc4557549f390e6e783138965d7184ddde8d1eed143de804e1c8166f6c32 &&
    sealed "$LAST10/launcher.sha256" 65 8025e1149afe86d474664a93b833da16d10e07f6f1e4b939904ab86174825e44 &&
    sealed "$LAST10/build-contract" 777 318a11c1ac9646d26c03bb6813169c4f33a7702f195a485368303c6c921baed5 &&
    [ "$(starttime "$LAST10/runner-start.stat")" = 26518977 ] &&
    [ "$("$B" awk '{print $1, $4}' "$LAST10/runner-start.stat")" = "20305 18722" ]
}
closed_g11() {
    private_dir "$LAST11" && ram_dir "$LAST11" &&
    private_dir "$N" && ram_dir "$N" &&
    sealed "$N/linux_direct16" 668432 9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015 &&
    [ ! -e "$LAST11/raw-status.tmp" ] && [ ! -L "$LAST11/raw-status.tmp" ] &&
    [ ! -e /proc/10716 ] &&
    [ ! -e /proc/9027 ] &&
    [ ! -e /proc/10723 ] &&
    sealed "$LAST11/launcher.sh" 38856 ca5d8113ec422a4b31aa226d7ec2e5acc1373166fd3e1b153f849669bf0bc664 &&
    sealed "$LAST11/argv.nul" 779 e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264 &&
    sealed "$LAST11/runner-start.stat" 252 5d70580eeaa8084555e14efdab7f152268210246790762e5735d535c0ea1a28f &&
    sealed "$LAST11/completion.json" 119 4e04282f7ba383db0c2c7f3b48ceb0056f50ef4c7c364755959c2120bb1b09b1 &&
    sealed "$LAST11/end.utc" 21 f3af34620f665fa4b5fea486f938d930f20e2efbe06975c628b4c4c48f7a79e0 &&
    sealed "$LAST11/raw-status" 2 1121cfccd5913f0a63fec40a6ffd44ea64f9dc135c66634ba001d10bcf4302a2 &&
    sealed "$LAST11/memory-samples.tsv" 39805 c9ef67da5663859f098956e02948067a5f5ab1cd2709a81eced2ce26896f263c &&
    sealed "$LAST11/runner.log" 12512081 81e018a9d6fb7fc85cd3df58958af1cbc25dbcb7d4d913e9c625d329292d9cb6 &&
    sealed "$LAST11/serial.log" 77615 e77d27274edefbc2a46c123d24364db8c9de02a61ba2ce954df569d801cc8eac &&
    sealed "$LAST11/host-boot-id" 37 0fb6cae3ee2863b9fd62581aa3cd9a8093cce66417c0a0c2dcf3fbffe7e44679 &&
    sealed "$LAST11/start.utc" 21 7641e77179c950f29bbefdc4bb2b909a4f6ff26eb0c8b68e7391ea7729d5dafb &&
    sealed "$LAST11/runner-pid" 6 0c88dcc9063b4e496cf004c6d9ab99c7a5dc9f005ebed54b9df4754a58d2fc05 &&
    sealed "$LAST11/launcher-pid" 5 fd776345fc089e919c08a113ccf6eff8d8d521acbf01ff4c25bbe07b932de9af &&
    sealed "$LAST11/supervisor-pid" 5 fd776345fc089e919c08a113ccf6eff8d8d521acbf01ff4c25bbe07b932de9af &&
    sealed "$LAST11/memory-observer.pid" 6 1b1971b36d4578188c6fb034405c3d235295157ee02993062ffa326ceea2dde7 &&
    sealed "$LAST11/launcher.sha256" 65 7466a791b6141d2d7488ec328c99cebaee190256d0c8c7437ddd6e0888728e07 &&
    sealed "$LAST11/build-contract" 777 318a11c1ac9646d26c03bb6813169c4f33a7702f195a485368303c6c921baed5 &&
    [ "$(starttime "$LAST11/runner-start.stat")" = 28750835 ] &&
    [ "$("$B" awk '{print $1, $4}' "$LAST11/runner-start.stat")" = "10716 9027" ]
}
identity() {
    [ "$("$B" id -u)" = 0 ] && [ "$("$B" uname -m)" = aarch64 ] &&
    [ "$(val /proc/sys/kernel/random/boot_id)" = "$BOOT" ] &&
    private_dir "$D" && ram_dir "$D" && previous && refused_g05 && closed_g06 && closed_g07 && closed_g08 && closed_g09 && closed_g10 && closed_g11 &&
    private_dir "$N" && ram_dir "$N" &&
    private_dir "$U" && ram_dir "$U" &&
    private_dir "$U/movd-01" &&
    sealed "$U/x64-sse-scalar-moves" 1129776 e917b07c0fec0ac5b574d29f54754b2a76676b3bc33ab237623d14219e399af5 && [ -x "$U/x64-sse-scalar-moves" ] &&
    sealed "$U/movd-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$U/movd-01/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$U/movd-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$U/tls-call-01" &&
    sealed "$U/x64-system-stack" 1062488 8ef62e6be2325554ad2f6136f177a4c3a35cb082a603324f33baf52845a942c5 && [ -x "$U/x64-system-stack" ] &&
    sealed "$U/tls-call-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$U/tls-call-01/run.stdout" 171 5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b &&
    sealed "$U/tls-call-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$U/half-store-01" &&
    sealed "$U/x64-sse-half-store" 1129456 dcbdd6990e3381bd2e168209ecbda9804b652effad22612308cc28237ba0070b && [ -x "$U/x64-sse-half-store" ] &&
    sealed "$U/half-store-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$U/half-store-01/run.stdout" 91 98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0 &&
    sealed "$U/half-store-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N15/movd-01" &&
    sealed "$N15/x64-sse-scalar-moves" 1129776 f57d80b33cafeda73648602fabfcb12ce2ac83c1f4ecf7968df5297caa6f4162 && [ -x "$N15/x64-sse-scalar-moves" ] &&
    sealed "$N15/movd-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N15/movd-01/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$N15/movd-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N15/tls-call-01" &&
    sealed "$N15/x64-system-stack" 1062488 393bac154a2924a9d8448a9e0f7071dd5a84a8e8b662252405f6d006f06cf050 && [ -x "$N15/x64-system-stack" ] &&
    sealed "$N15/tls-call-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N15/tls-call-01/run.stdout" 171 5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b &&
    sealed "$N15/tls-call-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N15/half-store-01" &&
    sealed "$N15/x64-sse-half-store" 1129456 a48cd0c86cfd0ebe0d287765899ea2b2c4ff697330f1260603d13b4384602d1a && [ -x "$N15/x64-sse-half-store" ] &&
    sealed "$N15/half-store-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N15/half-store-01/run.stdout" 91 98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0 &&
    sealed "$N15/half-store-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N15/movups-01" &&
    sealed "$N15/x64-sse-movups" 1129576 a61da6736edf446267436c03ac59e4d5688fc6c7325827346786b0f07defc773 && [ -x "$N15/x64-sse-movups" ] &&
    sealed "$N15/movups-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N15/movups-01/run.stdout" 73 53ed86a62c9c271f495322bc42c0a3f2aab5dd620ce00046a06d196356d5bee8 &&
    sealed "$N15/movups-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N16/movd-01" &&
    sealed "$N16/x64-sse-scalar-moves" 1129776 b34812485f8b43ce7acd31f104c12c90dc3f91f920e5fd9346ef0130f0350ad0 && [ -x "$N16/x64-sse-scalar-moves" ] &&
    sealed "$N16/movd-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N16/movd-01/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$N16/movd-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N16/tls-call-01" &&
    sealed "$N16/x64-system-stack" 1062488 794465d1473bf10baeef6899314b517735c5530fd6a1941a6a523bf3b69db827 && [ -x "$N16/x64-system-stack" ] &&
    sealed "$N16/tls-call-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N16/tls-call-01/run.stdout" 171 5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b &&
    sealed "$N16/tls-call-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N16/half-store-01" &&
    sealed "$N16/x64-sse-half-store" 1129456 1026792a3fa25b9bd0170bd24b0e2d6e1a5de6c255e4c9a54e5c53a7a22c8307 && [ -x "$N16/x64-sse-half-store" ] &&
    sealed "$N16/half-store-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N16/half-store-01/run.stdout" 91 98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0 &&
    sealed "$N16/half-store-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N16/movups-01" &&
    sealed "$N16/x64-sse-movups" 1129576 a0346a329175c280ed0fc4dff2d78969f1997f8587a913185927c648cf2f1012 && [ -x "$N16/x64-sse-movups" ] &&
    sealed "$N16/movups-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N16/movups-01/run.stdout" 73 53ed86a62c9c271f495322bc42c0a3f2aab5dd620ce00046a06d196356d5bee8 &&
    sealed "$N16/movups-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N16/movlhps-01" &&
    sealed "$N16/x64_movlhps_regression" 1129328 90f072ad645dd4e3b4eff4bd7356ba153cf14690b52057daf11ed8a065697f6d && [ -x "$N16/x64_movlhps_regression" ] &&
    sealed "$N16/movlhps-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N16/movlhps-01/run.stdout" 75 82d6de1a750328c4d0e0ac454accd5b5e81e3b56ecf1dcbeadff313736763626 &&
    sealed "$N16/movlhps-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N17/movd-01" &&
    sealed "$N17/x64-sse-scalar-moves" 1129776 8b21e249a627132bb9e1995e7732430322b2f76e31f3a4f9c9e1e6f3cdc9be34 && [ -x "$N17/x64-sse-scalar-moves" ] &&
    sealed "$N17/movd-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N17/movd-01/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$N17/movd-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N17/tls-call-01" &&
    sealed "$N17/x64-system-stack" 1062488 9991e504d68f2a28a288def73d165b56573d6d8a1821a124ee53799b6cc0fbaa && [ -x "$N17/x64-system-stack" ] &&
    sealed "$N17/tls-call-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N17/tls-call-01/run.stdout" 171 5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b &&
    sealed "$N17/tls-call-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N17/half-store-01" &&
    sealed "$N17/x64-sse-half-store" 1129456 2b074ffb241c6658f3385dadf99afbe968c31a62ac98a9c833b408c0599df7d2 && [ -x "$N17/x64-sse-half-store" ] &&
    sealed "$N17/half-store-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N17/half-store-01/run.stdout" 91 98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0 &&
    sealed "$N17/half-store-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N17/movups-01" &&
    sealed "$N17/x64-sse-movups" 1129576 d9821a7c5a892661520a4e235d6a5eb9547ef5035ccd06d79add623bdb4a9c40 && [ -x "$N17/x64-sse-movups" ] &&
    sealed "$N17/movups-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N17/movups-01/run.stdout" 73 53ed86a62c9c271f495322bc42c0a3f2aab5dd620ce00046a06d196356d5bee8 &&
    sealed "$N17/movups-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N17/movlhps-01" &&
    sealed "$N17/x64_movlhps_regression" 1129328 6aa4a4a7cf6d4c44970caeb537103f3b6234014c34cfba8cc8e273734b012edf && [ -x "$N17/x64_movlhps_regression" ] &&
    sealed "$N17/movlhps-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N17/movlhps-01/run.stdout" 75 82d6de1a750328c4d0e0ac454accd5b5e81e3b56ecf1dcbeadff313736763626 &&
    sealed "$N17/movlhps-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N17/rotate-byte-01" &&
    sealed "$N17/x64_rotate_byte_regression" 1129304 4f8d2b3ce58a42600f2548f27701ca0f197164b16fd07fb8f656e8adb1bf78ea && [ -x "$N17/x64_rotate_byte_regression" ] &&
    sealed "$N17/rotate-byte-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N17/rotate-byte-01/run.stdout" 69 2c4b335b864584d4a44f78b771c5505e04fe5419fa6cdaf944b9c7c9657e91ec &&
    sealed "$N17/rotate-byte-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/movd-01" &&
    sealed "$N/x64-sse-scalar-moves" 1129776 d989a9f2ee666bde322e9dc87505cd08e905f18498cf8e43e39ec56cecb07e38 && [ -x "$N/x64-sse-scalar-moves" ] &&
    sealed "$N/movd-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/movd-01/run.stdout" 99 d5328b40edbd6c641972e38cec9059c7e0f21cce025ea2590c6f5d2bee01b3bb &&
    sealed "$N/movd-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/tls-call-01" &&
    sealed "$N/x64-system-stack" 1062488 b580eb7dac24833804ebe5a6acb35c7d60abcde7b0b1eaf1fef391e3a7fa7b04 && [ -x "$N/x64-system-stack" ] &&
    sealed "$N/tls-call-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/tls-call-01/run.stdout" 171 5554cf0fb6ab0ce1cd9ab7b5994ab251a1b9e61a3c7b329c9a5453472df4827b &&
    sealed "$N/tls-call-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/half-store-01" &&
    sealed "$N/x64-sse-half-store" 1129456 c825266bbc412f4e3fa16e42e4208b8eec38b1ccb2a34938bfc7ba98f33b3c90 && [ -x "$N/x64-sse-half-store" ] &&
    sealed "$N/half-store-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/half-store-01/run.stdout" 91 98b36d17d8948ade12050ddfd49dbcc284734a67bab1851800b2521879976bf0 &&
    sealed "$N/half-store-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/movups-01" &&
    sealed "$N/x64-sse-movups" 1129576 d711178186a77c85e4eea30e7e042a0b4851b3854ead26f915f0df2b23023d86 && [ -x "$N/x64-sse-movups" ] &&
    sealed "$N/movups-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/movups-01/run.stdout" 73 53ed86a62c9c271f495322bc42c0a3f2aab5dd620ce00046a06d196356d5bee8 &&
    sealed "$N/movups-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/movlhps-01" &&
    sealed "$N/x64_movlhps_regression" 1129328 e9769d4ae1707b6dfe3d56f874282878edece3c67e5fde78573691403b9e8cc1 && [ -x "$N/x64_movlhps_regression" ] &&
    sealed "$N/movlhps-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/movlhps-01/run.stdout" 75 82d6de1a750328c4d0e0ac454accd5b5e81e3b56ecf1dcbeadff313736763626 &&
    sealed "$N/movlhps-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/rotate-byte-01" &&
    sealed "$N/x64_rotate_byte_regression" 1129304 e900a073a8813f5171919276248fc40ceba427c25b5042c4b507f8181e468faf && [ -x "$N/x64_rotate_byte_regression" ] &&
    sealed "$N/rotate-byte-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/rotate-byte-01/run.stdout" 69 2c4b335b864584d4a44f78b771c5505e04fe5419fa6cdaf944b9c7c9657e91ec &&
    sealed "$N/rotate-byte-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    private_dir "$N/imul-word-01" &&
    sealed "$N/x64_imul_word_regression" 1129184 cf42578e75d4c1a2418af28658a140553987883d2a5e3943ead39512c99811a1 && [ -x "$N/x64_imul_word_regression" ] &&
    sealed "$N/imul-word-01/run.status" 2 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa &&
    sealed "$N/imul-word-01/run.stdout" 59 399970fc019c40f2f8eec70c2c3e2570478cbe2477b4123e307b4d38ccc2e9cf &&
    sealed "$N/imul-word-01/run.stderr" 0 e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855 &&
    no_guest
}
inputs() {
    sealed "$R" 668432 9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015 &&
    [ -x "$R" ] &&
    sealed "$I" 9015808 4b73e7e01cb10f5cb97404595df34eda785f2cd8ed673e85ed40cfae93b465b3 &&
    sealed "$K" 15128968 fc6f2a37b8dafff46ac1ff66361503b1f6eeab0e2df680447299235b7d6453be &&
    [ "$(sha "$L")" = de9354274cf75ec36e280d3a1a072c4c5736bfb77299b1dba8a10c9ea6efbd3b ] &&
    [ -x "$L" ] &&
    [ "$(sha "$G/SHA256SUMS")" = 016f220abd48b3f026d11079b8fe3791c7ed098532052d7ace81523dc487e0e1 ] &&
    (cd "$G" && "$B" sha256sum -c SHA256SUMS) &&
    [ "$(sha "$LEGACY")" = 177cace0eceaf49f29114d45ca43c2d816605c34db642da5e31c24f236cff539 ] &&
    "$B" sha256sum -c "$LEGACY" &&
    sealed "$BASE" 682305938 91d4da61021610118583bac9bd1509312ca8f84ee63f12e548abfc27f8467d5f &&
    [ "$("$B" stat -c %a "$BASE")" = 444 ] || return 1
    for pair in libatomic.so.1:libatomic.so.1.2.0 libglib-2.0.so.0:libglib-2.0.so.0.8400.4 libpcre2-8.so.0:libpcre2-8.so.0.14.0 libslirp.so.0:libslirp.so.0.4.0; do
        link=${pair%%:*}; target=${pair#*:}
        [ -L "$G/lib/$link" ] && [ "$("$B" readlink "$G/lib/$link")" = "$target" ] &&
        [ "$("$B" readlink -f "$G/lib/$link")" = "$G/lib/$target" ] || return 1
    done
}
capacity() {
    # 1280 guest + 8 disk backend + max(280 startup,24 runtime+256 GPU)
    # +128 host +8 capture +16 evidence +16 extra, preserving all free CMA; no COW.
    "$B" awk '
    $1=="MemFree:"||$1=="CmaFree:"||$1=="SwapTotal:" {
        if(NF!=3||$2!~/^[0-9]+$/||$3!="kB"||seen[$1]++)bad=1
        v[$1]=$2
    }
    END{
        if(bad||seen["MemFree:"]!=1||seen["CmaFree:"]!=1||seen["SwapTotal:"]!=1||v["SwapTotal:"]!=0||v["CmaFree:"]>v["MemFree:"])exit 2
        free=v["MemFree:"]-v["CmaFree:"]; required=1736*1024
        printf "general_free_KiB=%d required_KiB=%d margin_KiB=%d\n",free,required,free-required
        exit(free<required?3:0)
    }' "$1"
}
snapshot() {
    "$B" cat /proc/meminfo > "$1.meminfo" &&
    "$B" cat /proc/mounts > "$1.mounts" &&
    "$B" cat /proc/uptime > "$1.uptime" &&
    "$B" date -u +%FT%TZ > "$1.utc"
}
starttime() { "$B" sed 's/.*) //' "$1" | "$B" awk 'NF>=20{print $20;n++}END{exit(n!=1)}'; }
observe() {
    exec 8>&-
    printf 'uptime pid starttime MemFree_KiB CmaFree_KiB VmRSS_KiB VmHWM_KiB\n'
    c=0
    while [ "$c" -lt 802 ] && [ ! -e "$S/raw-status" ]; do
        [ "$(starttime "/proc/$runner/stat" 2>/dev/null)" = "$ticks" ] || break
        t=$("$B" cut -d ' ' -f1 /proc/uptime)
        "$B" awk -v t="$t" -v p="$runner" -v st="$ticks" '
          $1=="MemFree:"{f=$2}$1=="CmaFree:"{c=$2}$1=="VmRSS:"{r=$2}$1=="VmHWM:"{h=$2}
          END{printf "%s %s %s %s %s %s %s\n",t,p,st,f,c,r,h}' /proc/meminfo "/proc/$runner/status" || break
        c=$((c+1))
        "$B" sleep 30
    done
}
runner() {
    set -- "$L" --inhibit-cache --library-path "$G/lib:$V/lib:$E/lib" "$R" "$K" "$I" 1280 12000000000 native \
        --graphics-boot-budget --max-calls=1650000 --progress=8000000 \
        --installed1280 --serial-stdin --rtc-host --native-kernel-zstd --rng-seed-host --runtime-stats --code-fingerprint \
        --disk-zstd="$BASE" --gpu-virgl=gl --gpu-output=720x1280:0:wide-y \
        --cmdline='console=tty0 console=ttyS0,115200 earlyprintk=serial,ttyS0,115200 nokaslr maxcpus=1 rdinit=/init nolapic noapic acpi=off hpet=disable fbcon=nodefer'
    printf '%s\n' "$@" > "$S/argv.txt" && printf '%s\000' "$@" > "$S/argv.nul" || die argv
    sealed "$S/argv.nul" 779 e934119d1462ff0e4f7a541caae6317910136855302267ab070fb413770d3264 || die argv_seal
    unset LD_PRELOAD LD_AUDIT LD_LIBRARY_PATH LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_LOADER_DRIVER_OVERRIDE LIBGL_DRIVERS_PATH
    export EXO_NATIVE_CAPTURE_DIR="$S/capture-01"
    export __EGL_VENDOR_LIBRARY_FILENAMES="$E/nvidia.json"
    printf 'EXO_NATIVE_CAPTURE_DIR=%s\n__EGL_VENDOR_LIBRARY_FILENAMES=%s\n' "$EXO_NATIVE_CAPTURE_DIR" "$__EGL_VENDOR_LIBRARY_FILENAMES" > "$S/environment.txt" || die environment
    printf 'wall_seconds=%s\nram_mib=1280\nhosted_layout=installed1280\nretired_limit=12000000000\nmax_calls=1650000\nprogress=8000000\nroot_backend=compressed_readonly\nnew_cow_bytes=0\n' "$WALL" > "$S/limits.txt" || die limits
    ulimit -c 0 || die core
    "$B" mkfifo "$S/input" && exec 8<>"$S/input" || die input
    snapshot "$S/start" || die start
    "$B" timeout -s TERM -k 5 "$WALL" "$@" < "$S/input" 8>&- > "$S/serial.log" 2> "$S/runner.log" &
    runner=$!
    printf '%s\n' "$runner" > "$S/runner-pid"
    "$B" cat "/proc/$runner/stat" > "$S/runner-start.stat" || die runner_stat
    ticks=$(starttime "$S/runner-start.stat") || die runner_start
    observe > "$S/memory-samples.tsv" 2> "$S/memory-observer.stderr" &
    monitor=$!
    printf '%s\n' "$monitor" > "$S/memory-observer.pid"
    "$B" sleep 1
    "$B" cat "/proc/$runner/cmdline" > "$S/runner.cmdline" 2>/dev/null || :
    "$B" cat "/proc/$runner/status" > "$S/runner.status" 2>/dev/null || :
    wait "$runner"; rc=$?
    snapshot "$S/end" || die end
    printf '%s\n' "$rc" > "$S/raw-status.tmp" && "$B" mv "$S/raw-status.tmp" "$S/raw-status" || die status
    exec 8>&-
    "$B" sha256sum "$R" "$L" "$K" "$I" "$BASE" > "$S/final-inputs.sha256" || die final_hash
    "$B" grep -E '^(native-presenter |virtio-gpu |gpu-virgl |runtime-stats |progress |stop=|guest-code-fingerprint )' "$S/runner.log" > "$S/frame-counters.log" || :
    printf '{"schema":"p1-g12-completion-v1","runner_raw_status":%s,"xorg_claimed":false,"kde_claimed":false,"panel_claimed":false}\n' "$rc" > "$S/completion.json"
    wait "$monitor" || :
    printf 'G12_COMPLETE raw_status=%s\n' "$rc"
    return "$rc"
}
[ "$#" = 1 ] || die arguments
case "$1" in
preflight)
    [ ! -e "$S" ] && [ ! -L "$S" ] && identity && inputs || die preflight
    capacity /proc/meminfo || die memory
    echo G12_PREFLIGHT_PASS
    ;;
launch)
    [ ! -e "$S" ] && [ ! -L "$S" ] && identity && inputs || die launch_inputs
    capacity /proc/meminfo || die memory
    "$B" mkdir -m 700 "$S" || die attempt_exists
    "$B" cp "$0" "$S/launcher.sh" && "$B" chmod 700 "$S/launcher.sh" || die launcher
    sha "$S/launcher.sh" > "$S/launcher.sha256"
    printf '%s\n' "$BOOT" > "$S/host-boot-id"
    printf 'source=8725ef5df3d32e8d699586880e7f425cba21dd72\ntree=4296242fe3615e7777b647e2127fdd730509a739\nbuilder=b594cfb14e521227debcc96c226199a3a5ab37c4\nbuilder_sha256=318cd1469ab930877275d7c0ba66d6e4f527538c9971a24a4d9b558322f71209\nrunner_sha256=9249d6026ca55a9f921cdcc647166d8ac8c8ef567ce50d311aea79c7d322a015\ncontract_sha256=6bb6e7f121038fe6b8af0aa8cdde294011bdd71949a46e6f077ae0f3a87ea318\nshared_libraries=native09_identical_native10_native11_native12_native13_native14_native15_native16_native17_native18_sha256sums\ncontrol_x64-sse-scalar-moves=native18\ncontrol_x64-system-stack=native18\ncontrol_x64-sse-half-store=native18\ncontrol_x64-sse-movups=native18\ncontrol_x64_movlhps_regression=native18\ncontrol_x64_rotate_byte_regression=native18\ncontrol_x64_imul_word_regression=native18\n' > "$S/build-contract" || die contract
    snapshot "$S/admission" && capacity "$S/admission.meminfo" > "$S/admission.memory" || die admission
    (trap '' HUP; exec 3>&- 4>&- 5>&- 6>&- 7>&- 8>&- 9>&-; exec "$B" setsid "$B" sh "$S/launcher.sh" _supervise) < /dev/null > "$S/supervisor.stdout" 2> "$S/supervisor.stderr" &
    printf '%s\n' "$!" > "$S/launcher-pid"
    printf 'G12_DETACHED launcher_pid=%s\n' "$!"
    ;;
_supervise)
    trap '' HUP
    private_dir "$S" && [ "$0" = "$S/launcher.sh" ] && [ "$(sha "$0")" = "$(val "$S/launcher.sha256")" ] && identity || die supervisor_identity
    "$B" mkdir "$S/supervisor-once" || die repeated_supervisor
    printf '%s\n' "$$" > "$S/supervisor-pid"
    "$B" cat "/proc/$$/stat" > "$S/supervisor.stat"
    [ "$("$B" readlink "/proc/$$/fd/0")" = /dev/null ] || die supervisor_stdin
    inputs || die supervisor_inputs
    snapshot "$S/final-admission" && capacity "$S/final-admission.meminfo" > "$S/final-admission.memory" || die final_memory
    "$B" mkdir -m 700 "$S/capture-01" || die capture
    runner
    exit "$?"
    ;;
*) die mode;;
esac
