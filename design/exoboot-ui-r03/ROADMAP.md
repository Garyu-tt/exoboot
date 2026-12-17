# R03 roadmap

| Gate | Scope | State |
| --- | --- | --- |
| Audit | Continue exact reviewed R02; inspect pending Windows qualification | Complete |
| Source | Three desktop fixes; one existing-client broker; read-only Web theme presentation | Implemented |
| Review | Independent native and host source reviews; bounded browser state review | Native, host and Web passed |
| Host regression | Rejection sequence, lifecycle, broker, HTTP, KVM, input, power, reconnect | 87 passed, 0 skipped |
| R20 | New exact-source gates before changed application compilation | Passed before both application builds |
| R21 | Two clean server builds per changed Windows application | Passed; all paired outputs match |
| R22 | Focused Windows and real-browser regression | Browser 32 passed; new Connect lists/popups passed; tray/Companion resize pending free input |
| R23 | Physical shared-theme propagation and real device behavior | Not run; separate acceptance required |
| R24 | Review PR and immutable reproducible delivery | In progress |
