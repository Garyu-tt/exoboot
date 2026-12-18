# Presentation validation / Проверка оформления

Snapshot: **18 December 2026**. Scope: documentation and presentation assets.

- 13 presentation documents inspected; 240 local link targets resolved.
- 27 distinct pinned Exoboot/Skrillex source paths verified against Git objects.
- 12 SVG files parse correctly; no scripts, foreignObject or external image dependencies.
- 14 PNG files decode correctly; Social Preview is 1280 × 640.
- 5 copied captures match their recorded SHA-256 exactly.
- English/Russian README content, shell examples and source links reviewed for parity.
- Independent agents reviewed the other project's claims, notices and acceptance boundaries.
- `git diff --cached --check` passes for authored files. The two verbatim OFL license copies retain one upstream trailing space each. Existing root licenses and runtime source files are unchanged.

The documented browser demo arguments were checked against the actual CLI. Firmware and Companion were not rebuilt in this presentation pass; earlier captures retain their exact provenance.

The [graphics validation manifest](../../design/public-identity/validation.json)
records byte hashes and the independent dark/light/small-size visual review.
The [media manifest](../assets/screenshots/provenance.json) records capture origin
and scope. Device compositions are explicitly labelled illustrations.

The checks above record local presentation validation on 18 December 2026.
GitHub publication and repository-settings verification are recorded separately
below. Neither changes the scope of the historical hardware evidence or
constitutes a software release. See [settings status](GITHUB_PRESENTATION.md).

## Русский

Проверены локальные ссылки и закреплённые пути источников, соответствие README
на двух языках, валидность SVG/PNG и хеши перенесённых снимков. Независимые агенты
проверили документацию соседнего проекта. Генератор, шрифты и схемы экосистемы
согласованы между репозиториями; первичные лицензии и функциональный код сохранены.

Это проверка оформления, а не новый аппаратный запуск или релиз. Исторические
испытания сохраняют собственную область применимости, а настройки GitHub имеют
отдельный явно указанный статус.

## Publication follow-up — 19 December 2026

[PR #292](https://github.com/Garyu-tt/exoboot/pull/292) contains the
presentation changes. All **67/67 pull-request workflow runs** associated with the initial
presentation head [`5aacb56e`](https://github.com/Garyu-tt/exoboot/commit/5aacb56ed30636fa869862fbdc6a740c6ffcb98b)
completed successfully. This statement refers to that exact revision;
subsequent documentation updates have their own CI status.

On 19 December 2026 (Europe/Kyiv), Description, Website and all ten Topics
were saved and read back from GitHub. Social Preview was uploaded, then
verified visually after reopening General settings. The
[settings record](github-settings.json) includes the saved preview URL and
the SHA-256 of the local PNG supplied for upload. This is separate from the
local validation snapshot above and adds no new hardware or runtime result.

### Русский

[PR #292](https://github.com/Garyu-tt/exoboot/pull/292) содержит изменения
оформления. Все **67/67 запусков workflow события `pull_request`** исходного коммита оформления
[`5aacb56e`](https://github.com/Garyu-tt/exoboot/commit/5aacb56ed30636fa869862fbdc6a740c6ffcb98b)
завершились успешно. Результат относится только к этой ревизии;
последующие обновления документации имеют собственный статус CI.

19 декабря 2026 года (Europe/Kyiv) Description, Website и все десять Topics
сохранены и прочитаны обратно из GitHub. Social Preview загружено и проверено
визуально после повторного открытия общих настроек. В
[записи настроек](github-settings.json) сохранены URL изображения и SHA-256
локального PNG, переданного для загрузки. Это отдельное завершение публикации;
оно не меняет историческую локальную проверку выше и не добавляет аппаратных
или функциональных результатов.

## Ukrainian edition — 19 December 2026

README.uk.md preserves the English/Russian content, commands, source links, image provenance and evidence boundaries. All three landing pages have English/Russian/Ukrainian switches. The translation was prepared by a separate agent and reviewed for terminology, claims and local link targets; no runtime source or original license changed. Current CI and final acceptance are recorded on the presentation PR.
