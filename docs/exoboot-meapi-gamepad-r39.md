# R39 - authenticated virtual Joy-Con input
MA_GAMEPAD (0x209) uses the existing authenticated management channel.
Payload: eight little-endian uint32 words (opcode, Joy-Con button mask,
LX, LY, RX, RY, ZL, ZR). Stick range 0..4095, neutral 2048;
trigger range 0..255. Digital trigger mapping at 128 in Nyx.
Invalid masks/ranges are rejected without replacing previous state.
State expires after 250 ms; session generation change, link shutdown,
physical button/stick activity and touch cancel remote input.
Host CLI refreshes a held state and sends a neutral release; no retry
of ambiguous requests. Nyx routes input through its existing Joy-Con UI
driver, not through a guest OS. Physical pad calibration is reacquired
after remote control. Local arbitration is not yet hardware-qualified.

ARM Nyx build: 518437 bytes; SHA256
363bc7f9ca26679a33ee0aedfbf7df2b1e79cce08a7428ac6c2ac60c4a53faed.
R38 activation attempted from authenticated physical R37; MA_ACTIVATE
returned ML_DENIED (2,0,0). Root cause unknown. No reload or new stage
attempt made; R38 candidate status not observable through current API.
The original R38 host artifact was preserved before R39 build.
R39 is host-tested and built, not deployed; no claim of physical
gamepad, LZ4 capture or OS-handoff acceptance.
