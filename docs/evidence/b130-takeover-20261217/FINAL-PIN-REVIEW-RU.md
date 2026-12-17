# B130: независимая приёмка финальных Nyx pins и LD14 docs

Дата: 2026-12-17. Reviewer: `extract_requirements`, независимо от автора
пяти файлов `exoboot_b130_audit`. Рабочее дерево:
`/workspace/scratch/cab492c50379/exoboot-integration`.

**Вердикт: APPROVE.** Проверены пять файлов с обновлениями pins/docs поверх
`8ecee23e1cfec7d658bda75b9b80017c62e6e3f6`. Открытых findings в этой добавке нет.
Reviewer эти файлы не изменял, commit/push и аппаратных операций не выполнял.

## Основание значений

Локальный `docs/evidence/b130-takeover-20261217/nyx-final-builds.json`:
55,230 bytes, SHA-256
`1a89ffb691a3260cb86c0f43a0063de6ef28ed64463914363eb275112292f2a1`.
Это точные bytes переданного build ledger, а не пересказ сообщения автора.
В ledger указан source `8ecee23e1cfec7d658bda75b9b80017c62e6e3f6`, clean
tracked tree до/после сборок и scope `source-build-only`.

Самостоятельно проверены все восемь записей: PASS, return code 0, новый пустой
build directory, PASS соответствующих link checks. Шесть наборов build flags
сопоставлены конфигурациям; в изменённых workflows flags не менялись. Для двух
повторов default и LD16 совпадают bytes/SHA обоих BIN и ELF. Maps отличаются;
ledger явно связывает это с различными путями build directories. Повторная
идентичность четырёх остальных конфигураций не заявляется.

| Конфигурация | Nyx bytes | Nyx SHA-256 |
| --- | ---: | --- |
| default | 800317 | `e478dc58f227a1aeae356a44654154ecfd7a9482fad68f7a369bf12a08839490` |
| profile7 | 809557 | `8bed429637da35475992f28c14cc54692ad3d9e2663dd2cc0f0272112ec1df9b` |
| profile14 | 824085 | `8373cfa4c8c93473b12749841b4ad5928230bbec4b82ced6b476b4db6138f486` |
| profile14 diagnostic | 824837 | `fec4de15beeae105c16459db2f1152e05bf614128a0474f17bbcebeeea626a78` |
| profile14 cache-v3 | 824957 | `6fe356936f1dc18f9ab0fb2dc14309854d370a0a6f7b231d9ef2db1c62f702c2` |
| LD16 banks | 830453 | `17030fa9fc927c1f2713a28f00552825ce5caee76ef2b55fbbc92e4791da9c3a` |

## Что проверено в diff

- Для обоих workflows и source test программа сопоставления прочитала
  `git show HEAD:<path>`, заменила только старые Nyx SHA/размеры значениями из
  ledger и получила побайтно текущий текст. Других изменений в этих трёх
  файлах нет: hard SHA/size gates не отключены, flags, control flow и runtime
  contracts сохранены. Старые пять Nyx SHA из активных gates удалены.
- В двух LD14 docs новые таблицы имеют точные source8ece, размеры/SHA ledger,
  корректную область build-only и различают единичные и повторные builds.
  Исторические R01 hashes, runtime/trial данные и ограничения не заменены
  новыми значениями. Старое утверждение о workflow в cache-v3 перенесено
  в прошедшее время: R01 workflow.
- Runtime v3.1 SHA
  `fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e`
  и путь `skrillex/linux-direct-elf4-cache-v31.bin` не изменены.
- Разница default invocation в двух workflows (`EXOBOOT_LINK_MAPS=1`)
  соответствует дополнительной записи map в `nyx/Makefile`; условие добавляет
  только linker `-Map` и не меняет compile definitions или source selection.
- Самостоятельно выполненный
  `python3 -B tests/test_linux_direct14_cache_v3_source.py`: **3/3 PASS**.
  `git diff --check`: **PASS**. Полная матрица сборок reviewer повторно не
  запускалась: фактические результаты и идентичность receipts проверены.

## Идентичность принятых файлов

| Файл | SHA-256 |
| --- | --- |
| `.github/workflows/exoboot-linux-direct14-assets.yml` | `2d8c2b2cb48b6634984d80b5e1c9f8b91ee33862ea82c9452ddd09f631c18199` |
| `.github/workflows/exoboot-r228-profile14-lab.yml` | `30362c58c1ca4e79d76a2f3e7515eb8b705b2706bbb31bf571627e2c0ce098cb` |
| `tests/test_linux_direct14_cache_v3_source.py` | `6878ee2cfede4c51b9b6c539d6ccc3214b4cd5081239f3c05c5df70b7505ecc1` |
| `docs/exoboot-linux-direct14-cache-v3.md` | `0f167956416fb876855928524ac44bc9a7374bf3041695554527aba3882158bf` |
| `docs/exoboot-linux-direct14-diagnostic-v2.md` | `fea78dc7c8cceb84b8e0df24ce15189613b367c850caa69cf63086d65ed8739c` |

Review не расширяет результаты до Windows execution, GUI acceptance или
физической работы Switch. Рабочий A и общий IPL не затрагивались.
