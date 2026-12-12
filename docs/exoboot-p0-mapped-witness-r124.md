# R124 - mapped fixed x86 translation witness on ARM64 Linux

Accepted R123 callable-link job 150746813281, run 49010068815:
all steps completed successfully, including 256 mapped native leaf
returns. R124 extends the source-pinned CI artifact test to the V2
Skrillex witness symbol, using the existing Linux native_code backend.
Map the image at its linked process VA using a non-destructive hint;
refuse a different address. Use R121 compact backing and caller-owned
workspace, receipt and context. Child process has a bounded alarm.
Three cases: translated fixed arithmetic block, explicit runner refusal,
and false completion without execution (must report mismatch).
Expected RAX 0x200000054, RCX 0x10000002a, next PC 0x10000400011.
Existing native backend supplies its own RW-to-RX generated code mapping;
the planned generated region is not used by this test. The child uses
the normal Linux stack, not the planned alternate stack.
Local strict x86-64 host syntax compile PASS. Actual ARM64 R124 result
requires hosted CI. No general guest boot, physical Switch execution,
firmware changes or deployment. Previous blocked installation not retried.
