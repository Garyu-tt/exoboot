# B130 / R03 / R04: независимая приёмка интеграции

Дата: 2026-12-17. Reviewer: `extract_requirements`.

**Вердикт по selective firmware/core/gateway port: APPROVE_SOURCE.**
Два найденных дефекта исправлены автором `skrillex_b130_audit` и повторно
проверены. Открытых блокеров по просмотренным изменениям не осталось.
Это приёмка исходников и целевых host-проверок. Финальные ARM-сборки,
новые бинарные pins, выполнение Win32 и аппаратная приёмка сюда не входят.

Рабочее дерево: `/workspace/scratch/cab492c50379/exoboot-integration`,
ветка `integration/b130-shared-ui-20261217`. Коммитов reviewer не создавал.
Снимок идентичности проверенных файлов находится рядом в
`B130_INTEGRATION_SOURCE_REVIEW_RECEIPT.json`; последующие изменения требуют
сверки с этим снимком.

## Merge и точный R04 source overlay

В merge R03 разрешены все шесть конфликтующих файлов:
две GitHub workflows, два документа Linux Direct14,
`tests/exoboot_meapi_link.c` и `tests/test_linux_direct14_cache_v3_source.py`.
В конфликтующих участках сохранены B130 guards/contracts и исторические
Nyx pins; добавления R03 вне этих участков сохранены. В LD14 docs добавлена
явная оговорка о происхождении старых build receipts.

До overlay проверены размеры и SHA256 всех 113 product inputs из
`source-freeze-r04.json`, а также его aggregate digest:
`e49e60b69a632fdcaeb4068ba0157564072c664ddff8c20d2388d028ad9f2269`.
Именно эти product bytes перенесены в integration. Старые R04 approvals
и результаты сборок не перенесены как новое доказательство.
Подробная квитанция: `r04-overlay-integration.json`.

После overlay reviewer реализовал только Companion Home layout в
`tools/exoboot/companion/src/ui.cpp`. Его независимо проверил
`skrillex_b130_audit`, с отдельным APPROVE_SOURCE и штатной записью gate;
отчёт находится в `tools/exoboot/companion/review/B130-HOME-INTEGRATION-REVIEW.md`.
Нынешний product digest:
`4124d13b48326212d7f5c2c1c0830799cade93b43167cb04a34b84ad9d60f3ec`.
Из 113 frozen inputs изменился только `ui.cpp`; исторический freeze не изменён.

Home объединяет middle/detail только для canonical `exoboot/home`.
Hardware и A/B slots также используют Dashboard renderer, но сохраняют
среднюю колонку. Home placement, clip, footer, Tab/F6 и Left/Right
согласованы с новой шириной. Zephyr shade использует собственную геометрию
`rail + middle + padding`, сохраняя Home scroll и focus restoration.

## Проверенный порт и закрытые findings

1. **Повторное удаление Back при неудачном attach — исправлено.**
   После переноса Back в middle старый fallback удалял `shell.middle`,
   затем отдельно уже освобождённый `shell.back`. Поздняя ошибка выделения
   presentation objects могла вызвать use-after-free/double-delete.
   В `nyx/nyx_gui/frontend/shared_navigation.c` Back теперь удаляется
   только вместе с родителем. Остальные родительские связи cleanup просмотрены.

2. **Новые callbacks обходили паузу profile14 assets — исправлено.**
   `exo_interface_tick()` может по истечению preview lease вызвать LVGL
   renderer; `exo_shared_nav_tick()` может обновить layout/labels.
   В первой версии они выполнялись даже при пропущенном `lv_task_handler()`
   и held/distrusted asset ticket. Теперь оба GUI loops вызывают их внутри
   того же разрешённого idle branch. `MA_INTERFACE` проверяет
   `admin_assets_idle()` до owner callback; одного `can_write=false`
   для операции, которая может обновлять отображение даже при чтении,
   недостаточно. Существующий LD16 retained/quarantine отказ также остаётся
   до callback.

Дополнительно просмотрены:

- Новая точная allowlist-команда `0x21e` на management lane; нет расширения
  до диапазона неиспользуемых opcode. Вызов owner остаётся после challenge,
  HMAC, generation/sequence и quarantine проверок.
- Копирование запроса до записи ответа при aliasing packet/output;
  ограничения размера request/reply; локальные действия не выдаются
  удалённому клиенту через `EXUI_PERM_LOCAL`.
- Один theme owner, version/CAS/lease, callback disconnect, существующая
  транзакция записи `nyx.ini`, возврат compatibility fields при ошибке записи.
- Сохранение B130 кода GUI/USB, detail cleanup и scroll, icon ID mapping,
  drawer dispatch, lifetime статических palette styles и обработка
  ошибок создания новой навигации.
- Gateway: ограниченная FIFO, единый существующий USB worker, привязка
  к session epoch, отсутствие автоматического повторения мутации,
  обозначение неизвестного результата после dispatch, bounded HTTP body
  и origin/loopback проверки до admission.

Все 13 файлов `exoboot/interface/*` побайтно совпадают с
`tools/exoboot/companion/shared/exo_ui/*`. Это проверка идентичности
общего ядра, без заявления о фактическом запуске Zephyr или аппаратных providers.

## Самостоятельно выполненные проверки

- После merge: `test_linux_direct14_cache_v3_source.py` — 3 PASS.
- После исправления asset boundary:
  `python -B -m unittest discover -s tests -p test_linux_direct14_asset_source.py -v`
  — 7 PASS.
- Текущий `tests/exoboot_meapi_link.c` собран GCC с
  `-std=gnu11 -O2 -Wall -Wextra -Werror -DEXO_AB_TRIAL_HOLD`
  `-DEXO_LD16_INVENTORY -DEXO_LD16_SD_TRIAL` и выполнен:
  48 ordered reads / 12 windows PASS; новая extension routing
  management-only / no-authentication-grant PASS; 200 simulated sessions PASS.
- Текущий unstaged diff: `git diff --check` — PASS.
- `git ls-files -u` — пусто, неразрешённых конфликтов нет.

Автор порта отдельно сообщил PASS portable core, Zephyr fixture и
gateway/browser suites; это не представлено здесь как самостоятельно
повторённое reviewer выполнение. Полный staged merge содержит ранее
существовавшие whitespace предупреждения в импортированных R03 логах,
лицензиях и vendor files; глобальный staged whitespace PASS не заявляется.

## Точные Nyx pins для обновления по новым build receipts

Ниже перечислены активные CI gates и связанные тесты/документы в просмотренном
дереве. Новые значения должен получить root из финальных сборок после
интеграции исправлений B130. Старые runtime asset SHA и historical trial
evidence не подменяются SHA новой Nyx-сборки.

| Профиль Nyx | Старый размер | Старый SHA256 |
|---|---:|---|
| default | 647677 | `956fe9629aa7c740d185679f5ce0b97aa7dbe92d1de3e3f89310ccf9701ed762` |
| profile7 | 656565 | `34ab827c170bdc0f6132234f8f801a5b20eda8e5a66069efaa3e70c0278f03f4` |
| profile14 | в данных gates не задан | `79d8eedb3f17b75e97676b51d9213e49c52d9bec04fd5543aa3353540c41462c` |
| profile14 diagnostic | в данных gates не задан | `af25f0d686e05decddc93650b66aa5125990ba9c28a7ab8018abac38e60bc560` |
| profile14 cache-v3 | 671565 | `815a109ffe842b2d684e852f9792fef3c2745149c745557afafc456fb0d3ccc8` |

| Файл | Строки перед обновлением | Значения |
|---|---|---|
| `.github/workflows/exoboot-linux-direct14-assets.yml` | 206, 207 | default размер, SHA |
| `.github/workflows/exoboot-linux-direct14-assets.yml` | 211, 212 | profile7 размер, SHA |
| `.github/workflows/exoboot-r228-profile14-lab.yml` | 171 | profile14 SHA |
| `.github/workflows/exoboot-r228-profile14-lab.yml` | 191 | diagnostic SHA |
| `.github/workflows/exoboot-r228-profile14-lab.yml` | 210, 212 | cache-v3 размер, SHA |
| `.github/workflows/exoboot-r228-profile14-lab.yml` | 231 | default SHA |
| `.github/workflows/exoboot-r228-profile14-lab.yml` | 236 | profile7 SHA |
| `tests/test_linux_direct14_cache_v3_source.py` | 11, 44 | cache-v3 SHA, размер |
| `docs/exoboot-linux-direct14-cache-v3.md` | 27, 28 | cache-v3 размер, SHA |
| `docs/exoboot-linux-direct14-diagnostic-v2.md` | 19, 23 | diagnostic SHA, profile14 SHA |

Поиск этих пяти SHA и трёх размеров по `.github`, `docs`, `tests` дал ровно
указанные 16 строк. В документах новые receipts следует явно связать с
новой ревизией; старое аппаратное наблюдение не становится наблюдением
новой сборки. Runtime v3.1 `fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e`
и его отдельный путь `skrillex/linux-direct-elf4-cache-v31.bin` сохранены.

Аппаратных действий reviewer не выполнял. Repository commits, push и PR
reviewer не создавал.
