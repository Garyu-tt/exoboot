# R133 - compact hosted stack profile

Accepted R132 ARM64 run 49013506192, job 150758111286. Actual log:
32 executions, 64 refusals/mismatches, changed-byte stack extents
3936/1712/1712 bytes. These are observed lower bounds, not a maximum.
Keep the 64 KiB baseline and add a separate 16 KiB hosted test with
the same fixed image, runner and 96 scenarios. Both report compact
backing bytes, table bytes and guard size. Require the bottom 4 KiB
unchanged as before. No claim of a qualified bare-metal stack size.
The layout regression independently checks 48 KiB savings and unchanged
placement of all preceding regions. Actual 16 KiB execution requires CI.
No firmware deployment, physical Switch operations, or retry of blocked
installation.
