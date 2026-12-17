# R02 validation and evidence meanings

## Confirmed results

| Scope | Result | Evidence |
| --- | --- | --- |
| Canonical generation | All 7 design outputs current; 118 assets / 293 shapes / 2,658 commands; 25 presentation entries current | Generator `--check` output; checked-in manifests |
| Design references | 73 editable SVGs and a 74-page vector PDF; selected Home/theme/update/Connect/mobile/notification pages visually inspected | `screens.json`, `screens/`, catalog export |
| Palette contrast calculation | Lowest tested text-role/background ratio 5.15 in Obsidian and 4.95 in Daylight | `review/contrast.json`; numerical palette calculation, not hardware certification |
| Web protocol fixtures | 3 tests passed | `node tests/exoboot_web_console.test.cjs` |
| HTTP regression fixtures | 11 tests passed | `python3 -B -m unittest discover -s tests -p test_meapi_http.py` |
| Web real renderer | 23 checks passed, zero runtime JS errors, Chromium 156.0.8078.149 | `review/web/result.json` and actual screenshots; synthetic gateway, own temporary browser profile |
| Native vector/cache/Zephyr fixture | GCC 14 C11 `-O2 -Wall -Wextra -Werror`: compile and run exit 0 | Native fixture receipt; reviewed changed inputs plus original dependencies checked |
| Existing Nyx regressions | 35 route checks and 46 Obsidian checks passed | `review/legacy-visual/`; three obsolete visual expectations updated after independent review, other assertions retained |
| Nyx target | Reviewed ARM build exit 0 | `review/nyx-build-status.json` and full log; binary 745,261 bytes |
| Companion Windows target | Two independent clean server builds exit 0; all eight output executables byte-identical | Companion `review/R02-reproducibility.json`, both logs/status files |
| Connect Windows target | Final native-control/caption/dropdown revision; two clean builds byte-identical | `tools/exoboot/connect/review/server-build/attempt05-06`; separate Windows receipt |
| Exodus | Host navigation fixture and SDL dummy smoke passed; two-directory NRO/ELF reproduction passed | Separate EXODUSx1 `docs/visual-r02` receipts |

Web checks cover original root/page identities, actual live control identities,
five equal root slots, Home branding, unavailable providers, language/local theme,
four-section drawer, focus restoration, held-controller neutral rearming,
390px hierarchy/detail/Back, untruncated Russian labels, 31 metric graphs and
one-shot fake power admission/cancellation. Fake ACK is not reported as physical
completion. Chromium focus is explicitly emulated for headless keyboard tests.

The Windows desktop qualification and final Connect revision have their own
receipts. They are not inferred from these host/browser results. Earlier source
review records are retained as point-in-time gates, not rewritten as test reports.

## Build identities

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| ExobootCompanion.exe | 1,814,528 | `cf8d7fa114d6ba2a963bef6f247bc4a3f771d37c3cf924c535576335a8e7cedf` |
| ExobootConnect.exe | 1,470,976 | `ba5804546a9bd42b3900e30f444229b8f6a08d9e82219d41a5ff36ca9dfcc851` |
| ZephyrHostPanel.exe | 102,912 | `16a40e383c51eaaa06c3e60f91b910f5e4f639ada7862cf19963980e90111af5` |
| nyx.bin | 745,261 | `a5b71604a7dcaa3f32c5f2e4105be5e41d172388a1e612fbbc5ec9c107b97cc8` |
| Exodus NRO | 9,465,912 | `6e04317abcfa9237a06195c093f534c1725d40f1235a6abab3a12d8c5dd41b28` |

## Actual defects found and corrected

- The initial C vector build found an icon/opcode name collision. Path operations
  now use `EXV_OP_*`; original icon IDs, numeric commands and geometry are stable.
  The failed build and scoped review were retained before the successful rebuild.
- SVG symbol IDs such as `language`, `pause` and `disconnect` shadowed real HTML
  controls. Generated symbols now use `exo-icon-*`; live-node identity and the
  actual Disconnect action are covered by the browser fixture.
- Gamepad focus re-entry originally allowed held activation. Neutral rearming,
  immediate ownership invalidation and edge-only activation close that path.
- Asynchronous power confirmation now revalidates the whole current admission
  state after the dialog, using the original single-send protocol path.
- Native independent review closed controller draft preservation, control
  subclass admission, header Tab cycle, render-target recreation and Connect
  short-work-area overlap before their respective reviewed builds.
- The browser's narrow Russian root label was visually crowded. A wider compact
  rail and bounded labels preserve full text; the real-renderer fixture checks it.

## Not established by this delivery

No physical-console flash, boot, reboot, runtime OS installation, autonomous A/B
rollback, theme-event latency below 100ms or hardware KVM performance is claimed.
Public Web has no owner-theme endpoint and exposes that limitation. Unsupported
provider functions remain unavailable. Source review/build success cannot fill
those missing contracts or substitute for a hardware test.
