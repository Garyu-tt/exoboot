# R100 - distinguish legacy boot from A/B rollback

After SD provisioning of R99, Hoag still enumerates and reports valid
R95-era supply/clock diagnostics. The new FPS opcode returns
BAD_REQUEST (3). This is not evidence of a confirmed B boot.
All IPL images checked on the SD during migration advertised 6.5.5;
the existing update channel only chainloads a strictly newer version.
The actual loaded IPL and A/B journal are not yet observed; an old
injected payload or rollback remain possible. No reboot was forced.

Add read-only --inspect to nyx_ab_init.py: validate both journal
records, sequence ambiguity, slot image structure and SHA256, expose
confirmed/trial slot and remaining attempts. Does not alter files.
Use on the next offline SD inspection to distinguish sequence 1
(no recorded trial) from consumed attempts or confirmation.
Do not infer successful boot from file presence alone.
