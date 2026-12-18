# Credits and acknowledgements

[English overview](../../README.md) · [Русское описание](../../README.ru.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)

This ledger distinguishes project direction, implementation records, upstream
copyright and acknowledgements. A Git author string records a contribution; it
does not by itself identify every person behind an account or establish ownership
of code inherited from another project.

## Project direction

**Mirbi (Garyu-tt)** is Exoboot's founder and the author of its concept and
architectural direction, as stated by the project owner. The
[repository](https://github.com/Garyu-tt/exoboot) and its history record development
under `Garyu-tt`. This credit does not replace the authorship of Hekate, Nyx,
third-party components or other contributors' changes.

## Hekate and Nyx

Exoboot is a fork of [CTCaer/hekate](https://github.com/CTCaer/hekate).
The original credits, retained in the
[previous README](../upstream/HEKATE_REFERENCE.md) and
[Nyx About implementation](../../nyx/nyx_gui/frontend/gui.c), state:

| Work | Original attribution |
| --- | --- |
| Hekate | © 2018 naehrwert, st4rk; © 2018–2026 CTCaer |
| Nyx GUI | © 2019–2026 CTCaer |
| Minerva Training Cell | CTCaer; see its [README](../../modules/hekate_libsys_minerva/README.md) and [upstream](https://github.com/CTCaer/minerva_tc). |

Individual files also retain contributions from rajkosto / Rajko Stojadinovic,
balika011, M4xw, SciresM, Atmosphère-NX, shchmue, Ced2911, Reisyukaku, shuffle2,
langerhans and others. Their precise scopes and original notices are in the
[source notice inventory](NOTICE_INVENTORY.tsv), not inferred from a blanket
project credit.

## Nix / Никс

The project owner requested a credit for **Никс (Nix)**. The presentation audit
could not verify a corresponding Git identity, authored file or specific
contribution in the inspected repository history, source notices, documentation
or issue/PR searches for `Nix` and `Никс`.

**Attribution remains pending.** No code, design asset, translation or
architectural decision is assigned to this person without a source record.
This is not a statement that no contribution occurred. An original material,
commit, issue, published statement or confirmed identity mapping can resolve it.

**Nyx** is the upstream graphical interface credited to CTCaer. Similar spelling
is not evidence that Nyx and the requested person are the same identity.

## AI-assisted development

Exoboot is developed with active use of large language models and autonomous AI
agents under human direction. Mirbi defines the concept, architecture,
requirements and quality criteria. Agents contribute implementation, research,
optimization, debugging and testing; multiple independent agents participate in
review and verification. The founder also invests personal funds, compute and
time in the work. These are the owner's stated development practices, not a
claim that every individual artifact has passed independent hardware acceptance.

The inspected Git history contains the explicit identities **ChatGPT**, **Codex**,
**Exoboot UI Agent**, **Exoboot UI Assistant**, and **Exoboot Hardware QA**.
Names are preserved as recorded; generic QA/UI identities are not assigned to a
particular model or person without additional evidence.

Examples that can be inspected:

- [Codex: shared navigation/theme contract tests, `12c5ad8f`](https://github.com/Garyu-tt/exoboot/commit/12c5ad8fd2e63def425c6a6b42ca98fda6c80d8e).
- [ChatGPT: physical fault and recovery evidence, `7aac17f2`](https://github.com/Garyu-tt/exoboot/commit/7aac17f251726af192869d57fe06f0d2ea4fe31a).
- [Recovered DeepSeek UI work, PR #285](https://github.com/Garyu-tt/exoboot/pull/285) and [unfinished checkpoint, #286](https://github.com/Garyu-tt/exoboot/pull/286). These are recovered work under review, not a completed integration claim.
- This public presentation revision: ChatGPT-assisted repository research,
  bilingual editorial work, graphics and documentation validation at Mirbi's
  request. Existing artwork and captured interfaces retain their own provenance.

AI assistance does not transfer authorship of upstream code to an agent, its
vendor or the project founder. Test and build claims are linked to evidence in
[Status](STATUS.md), and captured images to [Media provenance](MEDIA_PROVENANCE.md).

## Recorded Git contributors

The following human or account labels occur as Git authors in the fetched
history. This is a historical contributor list, not a ranking and not a claim
that every name directly contributed to the Exoboot-specific layer. It includes
inherited Hekate history. The grouped spelling variants are retained explicitly.

| Recorded author labels | Recorded author labels |
| --- | --- |
| Aurora Wright | CTCaer / Kostas Missos / `ctcaer@gmail.com` |
| Ced2911 | Chris Atkin |
| Christian Clauss | CrimsonMaple |
| Dave Murphy | Drakia |
| Edouard DOUBET | Franz-Josef Haider |
| Garyu-tt | Guillem Orellana Trullols |
| Hunter | Jason Tomsic |
| M4xw | Nichole Mattera |
| Pablo Curiel | Pika |
| Rajko Stojadinovic | Rei |
| Robin Lambertz | Selver-gba |
| Steven Mattera | Stéphane Lesimple |
| TehPsychedelic | Thomas Makin |
| Yule Hou | balika011 |
| friedkeenan | misson20000 |
| nwert | shchmue |
| st4rk | tesnos |

The live [commit history](https://github.com/Garyu-tt/exoboot/commits/master/) is
authoritative for commit-level attribution. The source headers remain
authoritative for their own copyright notices.

## Acknowledgements

The inherited Hekate/Nyx acknowledgements name **derrek, nedwill, plutoo,
shuffle2, smea, thexyz and yellows8**, and greet **fincs, hexkyz, SciresM,
Shiny Quagsire and WinterMute**. They are retained as upstream acknowledgements,
without inventing a more specific Exoboot role.

The project also depends on the work of the authors and maintainers of:

- **LittlevGL/LVGL**, **FatFs**, **bcl**, **BLZ**, **LZ4** and **elfload**, whose actual in-tree notices are mapped in [Third-party notices](THIRD_PARTY_NOTICES.md).
- **devkitPro/devkitARM**, GNU Make and the host compiler/tooling used by the recorded build workflows.
- **Work Sans Project Authors**, for the presentation typeface under SIL OFL 1.1; the source fonts and license are retained with the graphics generator.
- **Lucide/Feather**, for the retained Zephyr wind artwork in the reviewed UI source package.
- **LLVM-MinGW**, **CMake**, **Ninja**, **zlib/puff** and **Microsoft WebView2**, as documented in the Companion and Connect review branches.
- **Linux**, **Switchroot/L4T**, **NVIDIA's Tegra platform**, **Mesa/VirGL**, **QEMU**, **Alpine** and **Ubuntu**, used in the experiments and controls linked in [Status](STATUS.md). Use of an external platform or control does not make its authors Exoboot contributors or imply their endorsement.

## Audit scope

The audit inspected `master` at `fbf9cde4ddf26039fd1df3af3aa38d9f5fca9781`,
fetched Git author history, original source headers, the existing LICENSE and
README, open integration PRs #244 and #274–#291, and selected immutable evidence
and notices from those branches. The dated snapshot is **2026-12-18**.

The notice inventory is a reproducible text scan of tracked source files at that
baseline; it supplements the original files and does not replace their license
texts. Dependencies added in later branches retain their own notices and must be
reviewed at integration time. No license was changed by this presentation work.
