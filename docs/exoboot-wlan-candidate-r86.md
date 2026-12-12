# R86 - native Nyx WLAN candidate build

Parent 5b71f8e3. Add an explicit Makefile target, using the normal
Nyx object set, with an independently compiled GUI object and
a freshly built station-only WPA2 object from the pinned upstream
2.11 archive. No implicit dependency download. No change to the
default all target. Candidate is an ELF under the ignored build
directory, not converted into a bootable payload or published
into output/. No hardware provider or runtime invocation.

Run from repository root in devkitARM/MSYS2:
  make -C nyx wlan-candidate WLAN_ARCHIVE=../build/exo-wpa-2.11.tar.gz NYXECHO=echo

The archive is resolved relative to nyx/ and verified by the
existing R85 script. Candidate target removes the previous final
ELF before validation and writes a temporary ELF, publishing the
candidate filename only after verification. A failed recipe after
object compilation begins is not a valid new build. Do not run
multiple candidate builds concurrently in the same worktree.
No automatic installation or activation.

tools/check_wlan_candidate.sh verifies ARMv4T ELF attributes,
zero undefined symbols, required entry points, absence of
newlib _malloc_r/_sbrk_r, authenticator/laboratory symbols,
and the read-only candidate GUI identity string. The candidate
label explicitly says that the radio is unavailable. GUI source
uses an opt-in compile flag only for this separate object.
The UI is compiled, not rendered or tested on the console.

Acceptance: wrong and missing archive rejected, no final ELF
left by either negative case, valid rebuild PASS, subsequent
standard make all PASS. Normal ELF excludes wst_open/wsr_begin.
Normal output/nyx.bin is 585285 bytes and unchanged SHA-256
b19c5465d810e824866c1508526e436f6d260b377f6e40022d7a072295c49c8e.
Candidate ELF size sections: 548848 text, 82953 data,
2323504 BSS. No arena reservation or physical provider yet.
Existing unused GUI helper and RWX linker warnings persist.
Not a boot test. No device contact, no production firmware change.
