# R102 - physical A/B boot and FPS evidence
On owner-connected Hoag after R101 SD IPL migration, authenticated
PCIE_FPS returned SD3=20 (0x14), LDO1=192 (0xc0),
FPS_CFG0/1/2=40/42/40. The R98+ command was absent before migration.
Read-only update preflight for the original A image
79c87e2263fa74131ded49a5b9a6b3d7790ad6e976fc7a866bfeb1d27c5dacdf
returned slot 0; the R99 A/B implementation checks runtime good slot,
absence of pending trial and both image digests before returning OK.
This supports successful B boot and confirmation. No new activation
or rollback was exercised, and SD metadata was not directly reread.

SD3 is FPS0-controlled, up slot 2, down slot 4, selector 1.8 V,
POK asserted. LDO1 is direct-mode controlled, mode disabled,
selector 1.05 V, POK absent. Physical voltage remains unknown.
Management clock raw 0, resource flags 185, link not observed.
SD3 mode bits alone must not be interpreted as disabling its supply.
Do not change shared rails without board-specific qualification.

Host-only pcie-readiness-fps combines resource, supplies, clock, FPS,
and repeated resource evidence. Reject mismatched identity and
unexpected errors; retain legacy rejection as missing evidence.
Report observed FPS ownership without asserting rail voltage or
authorization to write. Local tests: readiness 10/10, admin 12/12.
Live combined command PASS. No device register writes or reboot.
No firmware build needed; hosted CI not verified.
