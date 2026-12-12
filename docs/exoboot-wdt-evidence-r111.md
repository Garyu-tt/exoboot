# R111 - watchdog register evidence and scoped provider binding

Add a read-only version 2 observation request to the existing watchdog
status operation. Sample the already defined TMR9 PTV and WDT4 CONFIG
registers twice; reject inconsistent and all-ones readings. The original
version 1 completed-poll counters remain unchanged. Host reports raw
programming and decoded fields, not timer ownership or successful reset.
No new timer arm, reset or write operation is exposed.

Fix scoped USB watchdog completion so a missing or mismatched disarm
callback cannot operate the armed timer. Original callback is bound at
arm time. This is software provider identity, not cross-module hardware
ownership or proof that a timer has stopped.

Local watchdog C test: four read faults and four inconsistent samples,
mismatched disarm, timing and one-shot regressions PASS.
Python admin 16/16 PASS. Native Nyx build PASS, 599877 bytes, SHA256
767f020663c5477e5917ab01b36edaefc2b60115042348c28112c223100b0d55.
Existing linker RWX warning remains. USB device enumerated before work.
R111 not deployed; physical register observations and watchdog reset
recovery remain unverified. Prior blocked deployment not retried.
No PMIC writes; Safe profile and hosted CI not checked.
