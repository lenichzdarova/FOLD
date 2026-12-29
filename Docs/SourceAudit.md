# FOLD · Аудит исходников прототипа

29 декабря 2026 года, UE 5.8.4. Исходная ревизия `bd22d63`, состояние перед повторной проверкой `d4447b3`. История удаления уровней и зависимостей приведена в [LegacyAudit.md](LegacyAudit.md). Результаты предыдущих прогонов хранятся в [Verification.md](Verification.md).

## Охват

По дереву Git в исходной ревизии в Source было 168 файлов. К началу этой проверки 131 путь уже отсутствовал, 37 оставались, из них пять совпадали с оригиналом. В этой итерации убраны ещё десять исходных путей. Все 27 оставшихся файлов отличаются от исходной ревизии. Статус пути не определял решение. Проверялись текущие точки входа, назначения объектов, последствия удаления, работа с данными, завершение операций и время жизни.

Для поиска переносов использовался `git diff --find-renames=30% --diff-filter=R bd22d63 d4447b3 -- Source`. Дополнительно к файлам с прежними именами Git связал шесть путей с Contracts/StorableObject.h, Core/FOLDActorsDataStorage.h, Core/Misc/FOLDStatics.h, парой GameplayActors/FOLDActor и PlayerController/FOLDPlayerInputHandler.h. Для переписанных систем связь определялась по назначению и вызывающему коду. В конце документа учтён каждый исходный путь, включая Build.cs и Target.cs.

Помимо Source в прототипе были Tools/Build.bat, четыре файла конфигурации, дескриптор проекта и 12 файлов поставки GameplayMessageRouter. Последние совпадают с исходной ревизией. В Runtime отправляются события боя и готовности Experience. Редакторские узлы сообщения остаются частью поставки плагина. Tools/Build.bat вызывает Verify и RunUAT. Цель Editor подключает два редакторских модуля, цель Game их не требует. Перечень остальных подключённых модулей и основания сохранения транзитивных зависимостей приведены в [аудите систем](LegacyAudit.md).

## Исправления и проверки

| Сценарий до правки | Причина | Решение | Как проверить |
| --- | --- | --- | --- |
| Начальные характеристики можно было задать двумя путями | Неиспользуемый фрагмент импортировал таблицы поверх Attributes и перед StartingRanks | `1103f2e` оставляет один расчёт. Все семь значений SPECIAL и единственная запись BigGuns выгружены через UE в [PrototypeStats.json](../ArtSource/Characters/PrototypeStats.json) | FOLD.Progression.Training проверяет исключение для NPC, неверный SPECIAL, отрицательный ранг, чужой тег и неизменность предыдущего листа |
| Повторное чтение одного массива слота отклонялось | Decode укорачивал входной массив на размер CRC | `4038e4e` ограничивает FMemoryReader длиной полезных данных. FOLDSlotStorage повторно использует оригинал | Дважды декодировать одни байты. Проверить чтение резервной копии после прерванной записи |
| При отказе записи исчезал последний исправный снимок, отсутствующий UObject разыменовывался | Выходной буфер очищался заранее | `4038e4e` проверяет объект, накапливает результат отдельно и заменяет буфер после успеха | FOLD.Save.ObjectSnapshot и проверка Encode с пустым источником. Лишний байт отклоняется |
| Общий базовый актор обходил компоненты после восстановления, у персонажей обработчик ничего не делал | Единственное полезное действие выполняют ворота | `4038e4e` оставляет IStorableObject на AFOLDGate. Событие приходит после фиксации ролей | FOLD.Settlement.Restore и повторное открытие карты после сохранения |
| Удержание WASD давало разный путь при разной частоте кадров, движение по диагонали ускорялось | На каждый вызов добавлялось 50 см, привязки не учитывали время | `21447fc` умножает скорость на время и ограничивает длину вектора единицей | FOLD.Camera.Motion, сравнение 30, 60 и 120 шагов за секунду, половинное отклонение, завершение поворота |
| Без тега активировалось действие с именем IA_Battle | Обработчик искал его по имени внутри IMC | `21447fc` назначает Input.ToggleCombat в DA_DefaultInputConfig. У всех шести команд один поиск | FOLD.PlayMode.Input и проверка в PIE с открытым и закрытым окном |
| Для разговора и взятия предмета выбиралась стрелка | Данные использовали Dialog и Take, игровой код возвращал Talk и PickUp | `21447fc` переносит иконки на Talk, PickUp и Loot. Компонент фокуса управляет своим виджетом и не снимает чужой при смене карты | Семь значков DA_ControllerConfig, проверка отличия разговора от стрелки и подсчёт объектов в PIE |
| При загрузке корректирующих поз в редакторе терялась модель манекена | В 14 пакетах Manny и трёх Quinn остались старые пути PreviewSkeletalMesh и RetargetSourceAsset | `7ff9ceb` исправляет обе ссылки на модели в ControlRig. Позы обновлены из связанных AnimSequence | Повторное открытие в новом процессе UE, сравнение скелета, исходной анимации, базовой позы и всех 129 имён |

## Удаления, миграции и границы

- До удаления проверены обращения в C++, настройках, скриптах, Asset Registry и сериализованных файлах. Поиск по строкам ANSI и UTF-16 дополнял проверку hard, soft, management и searchable name ссылок. В первоначальную выборку из 560 файлов входили локальный DLG_NightShiftStudy и шесть файлов сохранений. Проверки игрового процесса используют отдельные тестовые слоты.
- Два пакета старых таблиц не имели внешних ссылок. В трёх определениях Mutant, Raider, Slaver нет фрагмента импорта. Сохранены сами определения, полные кривые дверей, виджет WBP_Cursor и исходные рисунки. Убраны только перенаправители без входящих ссылок NewDataAsset, DoorLocationCurve и DoorRotationCurve. Вернуть исходные пакеты при необходимости можно из `d4447b3`.
- Убраны невостребованный WorldTravelHandler с постоянным отрицательным результатом случайной встречи, пустой заголовок модуля, обёртки GetActorByTagStatic и GetActorGuid, ветка сохранения группы внутри локации и обход Outer в поиске мира. Вызовы получения группы и игрока идут от объекта со своим миром.
- Сохранены миграции версий слотов, перенаправления для фактических сохранённых классов, поля LastTimeVisited и ControlRotator, присутствующие в шести локальных файлах. Повторно читать старые слоты нужно через UFOLDSaveGame и этап проверки ссылок. Старые INI-переопределения времени и штрафа за кражу читаются при отсутствии новых значений. Преобразование полей FFOLDCondition в группу правил выполняется при загрузке.
- В конфигурации оставлено дерево из 22 записей навыков. Для 12 тегов источником уже служат объявления UE_DEFINE_GAMEPLAY_TAG. Ещё 18 устаревших записей остались без потребителей после переноса значков и удаления таблиц. Старые масштабы осей контроллера выключены. Enhanced Input и игровые привязки сохранены.
- Граф Runtime без Tests по Tools/AuditDependencies.py содержит 282 файла, 169 направленных пар папок и 526 включений между папками. Для 143 заголовков это 59 пар и 95 включений, взаимно достижимых папок нет. В полном графе 19 папок одного модуля взаимно достижимы через реализации. Это ограничение при возможном разделении модуля. Первоочередная граница для будущей работы проходит между операциями кампании и их экранным представлением. Делить модуль до появления самостоятельного потребителя не требуется.

## Проверка UE 5.8.4 Win64 Development

Исходный результат до этой итерации в FOLD-vbcnv7_w и FOLD-g9zh10hk составлял 85 успешных проверок. Папки FOLD-* ниже находятся в Saved/Automation. В изолированной копии Saved/Final15 сверены 985 отслеживаемых файлов игры, плагинов, настроек, инструментов и контента, включая исправленные позы. Отличий в содержимом после нормализации переводов строк нет. Локальный DLG_NightShiftStudy в копию и публикацию не входит.

| Проверка | Результат | Локальные материалы |
| --- | --- | --- |
| Verify.py --source-only, unittest discover -s Tools | 143 заголовка, 87 обязательных тестов, 4 из 4 проверок инструмента | Tools/VerifySource.py, Tools/test_verify.py |
| Отдельная сборка в Saved/Final15 | После миграции тегов 87 из 87 без пропусков и предупреждений, ValidateOnly вернул 0 ошибок и 0 предупреждений | Saved/Final15/Saved/Automation/AuditInput |
| Asset Registry, CompileAllBlueprints, загрузка карт | 548 пакетов в /Game, 0 ObjectRedirector, скомпилированы 17 Blueprint. Загружены Transition, L_FOLDSettlement, L_FOLDDepot, L_FOLDRange. Все шесть привязок ввода и семь значков найдены. Во всех трёх процессах 0 ошибок и 0 предупреждений | Saved/Final15/Saved/Automation/AuditRegistry |
| FalloutOldEditor без Unity | 2364,17 с, 257 действий. Все 173 файла .cpp в Source собраны по отдельности. ValidateOnly без ошибок и предупреждений, 87 из 87 без пропусков и предупреждений | Saved/Automation/FOLD-ugc4x8dm |
| FalloutOldEditor с Unity | 177,29 с, 28 действий. ValidateOnly без ошибок и предупреждений, 87 из 87 без пропусков и предупреждений | Saved/Automation/FOLD-jh74vhh2 |
| Упаковка и запуск | BuildCookRun 427,10 с, 750 пакетов, cook без ошибок и предупреждений. Без карты загрузилась Transition. Отдельно запущены Settlement, Depot и Range. Код выхода каждого процесса 0, в каждом загружены 95 текстур Retro | Saved/Final15/Saved/CookCodeAudit.log, CodeAuditDefault.log и CodeAuditL_FOLD*.log |

### Проверки игрового поведения

В отдельном процессе редактора запущен PIE с RenderOffScreen. Ввод подавался через Enhanced Input, меню открывалось кликами Slate, для выбора целей и диагностических команд применялся FOLD.PIE.Probe. Это автоматизированный прогон. Наблюдения относятся к этой версии игры и тестовым слотам.

- В AuditControl.log поворот изменил угол с 45° до −45°, затем Tick камеры остановился. При подаче X = 0,1 координаты изменились с X = −200 и Y = 0 до X = −142,12 и Y = −57,88. При открытых инвентаре и подтверждении повторные команды не меняли положение и угол. После закрытия окон поворот снова работал, бой включился и выключился.
- В L_FOLDSettlement герой поговорил с врачом, принял его в отряд, взял предмет и открыл ворота. После трёх рейсов в L_FOLDDepot и обратно у группы сохранились два участника, шесть предметов и 12 патронов. Проверены запись и загрузка отдельного слота, затем загрузка контрольного FOLDVillageQA с предыдущего среза.
- В L_FOLDRange проверены выстрел, перезарядка, смена руки, бросок и передача хода. После выстрела осталось 11 патронов, после броска в инвентаре осталось пять предметов. В четырёх сессиях после Stop и двух проходов GC счётчики PIE-миров, персонажей, камер, компонентов курсора и игровых экранов вернулись к нулю.
- В AuditMenu.log учтено, что WBP_Cursor создаётся под GameInstance в Transient, поэтому отбор только по UEDPIE не показывает этот виджет. В отдельном прогоне подсчитаны все экземпляры виджета и камеры, исключая CDO. В Transition их нет, во всех девяти игровых замерах ровно по одному. После Stop и GC их нет. Это проверка наблюдаемых объектов, она не исключает других утечек.
- После сохранения открытых ворот проверено их закрытие, загрузка, переход в депо, возврат, новый запуск и «Продолжить». При закрытии у створки смещение (0, 0, 0) и QueryAndPhysics, после восстановления (150, 150, 0) и QueryOnly. Последний прогон проведён с обновлёнными позами без предупреждений анимации.

Снимки PIE показывают [поворот и движение камеры](Evidence/AuditControlPan.png), [загрузку прежнего слота](Evidence/AuditLoadOld.png), [переход в депо](Evidence/AuditTrip0.png) и [продолжение из меню](Evidence/AuditContinue.png). Полные локальные журналы находятся в Saved/Final15/Saved/Automation/FoldQA.

### Производительность

Упакованная Development, Win64, 1920 × 1080 с рендером вне экрана. Основной запуск каждой карты без профайлера завершился с кодом 0. Повторные запуски с -csvCaptureFrames=1200 -csvNoProcessingThread также завершились с кодом 0. Для каждого показателя взяты последние 300 кадров. Время в мс, p95 соответствует 285-му значению в упорядоченной выборке. Папка CSV находится в Saved/ReleaseCodeAudit/Windows/FalloutOld/Saved/Profiling проверочной копии.

| Карта и время файла | Кадр, медиана / p95 | Игровой поток, медиана / p95 | Медиана DrawCall/SlateUI |
| --- | ---: | ---: | ---: |
| L_FOLDSettlement, 210829 | 8,690 / 9,252 | 3,109 / 3,884 | 79 |
| L_FOLDDepot, 210848 | 8,151 / 9,007 | 1,752 / 2,112 | 2 |
| L_FOLDRange, 210904 | 8,700 / 9,859 | 3,240 / 4,321 | 79 |

Параллельно шла раздельная компиляция. Этот замер характеризует запуск при текущей нагрузке. При прямой загрузке депо нет переданного из другой карты героя. Для оценки полного HUD нужен переход из поселения. Ранее воспроизведённая проблема завершения фонового CSV движка остаётся отдельной от синхронного замера.

### Обнаруженные ограничения

- При первой замене PreviewSkeletalMesh в изолированной копии проверка обнаружила вторую ссылку RetargetSourceAsset и устаревшие данные анимации. Повторная запись при работающем PIE получила ошибку перемещения пакета в UpdatePoseLinks.log. После штатного выхода из PIE изменения повторены с исходных пакетов. UpdatePoseLinksRetry.log и FinalPoses.log завершены без ошибок и предупреждений.
- Для пересборки изменённых отражаемых типов прерван только предварительный UBT FOLD-995eu64z. В зачёт вошли завершённые сборки. На запуске системного редактора до очереди тестов по-прежнему появляются две записи LogAutomationTest с текстом Condition failed, при D3D12 также предупреждение о выключенном 16-битном TSR. Их контекст и контрольный запуск без FOLD описаны в [предыдущем отчёте](Verification.md).
- Три демонстрационные карты Epic в StarterContent по-прежнему перечисляют отсутствующие пакеты статического освещения Advanced_Lighting_BuiltData, Minimal_Default_BuiltData и StarterMap_BuiltData. Все три карты отдельно загрузились в UE без предупреждений в InspectSamples.log. Для них освещение не пересобиралось. Они не входят в маршрут игры и в список карт упаковки.
- Непрерывный длительный сеанс и ручная оценка чувствительности на разных устройствах в эту проверку не входят. При смене устройства проверять реальное удержание, отпускание на границе модального окна и скорость на медленных кадрах. Нужные проверки экранов и контентного редактора отслеживаются отдельно в #12 и #14.

## Ведомость исходных путей

Статусы относятся к пути из bd22d63. «Убран ранее» означает отсутствие этого пути уже в d4447b3, в том числе после переезда. «Убран сейчас» означает удаление или замену в этой итерации. «Обновлён» означает сохранённый путь с изменённой реализацией относительно прототипа. Сведения о парных заголовках и реализациях с одинаковым решением объединены.

| Путь в bd22d63 от Source | Исходный путь | Решение и действующий код |
| --- | --- | --- |
| `FOLD_Test/FOLD_Test.Build.cs`<br>`FOLD_Test/Private/FOLD_Test.cpp`<br>`FOLD_Test/Public/FOLD_Test.h` | убран ранее | Пустой тестовый модуль убран. Проверки находятся в Source/FalloutOld/Tests и редакторских модулях. |
| `FalloutOld.Target.cs` | обновлён | Цель Game V7, порядок включений UE 5.8. Только игровой модуль. |
| `FalloutOld/AI/AIControllerBase.cpp`<br>`FalloutOld/AI/AIControllerBase.h` | убран ранее | AAIController ведёт Pawn. Решения принимает FOLDTactics, движение использует задачи GAS. |
| `FalloutOld/Core/FOLD_ActorRefSubsystem.cpp`<br>`FalloutOld/Core/FOLD_ActorRefSubsystem.h` | убран ранее | FOLDActorRefSubsystem хранит слабую ссылку на компонент роли. Убраны неподключённые статический поиск и запрос GUID. |
| `FalloutOld/Core/FOLD_ActorsDataStorage.cpp`<br>`FalloutOld/Core/FOLD_ActorsDataStorage.h` | убран ранее | FOLDActorsDataStorage публикует весь снимок после проверок владельцев и сериализации. |
| `FalloutOld/Core/FOLD_GameInstanceBase.cpp`<br>`FalloutOld/Core/FOLD_GameInstanceBase.h` | убран ранее | FOLDGameInstance регистрирует стадии Modular Gameplay. Состояние кампании хранит FOLDCampaignSubsystem. |
| `FalloutOld/Core/FOLD_GameMode.cpp`<br>`FalloutOld/Core/FOLD_GameMode.h` | убран ранее | FOLDGameMode запускает Experience и размещает группу после восстановления. |
| `FalloutOld/Core/GameLog.cpp`<br>`FalloutOld/Core/GameLog.h` | убран ранее | Глобальный указатель виджета удалён. FOLDCombatLog передаёт события через GameplayMessageRuntime. |
| `FalloutOld/Core/GameTimeSubsystem.cpp`<br>`FalloutOld/Core/GameTimeSubsystem.h` | убран ранее | FOLDWorldStateSubsystem хранит минуты мира. Маршрут начисляет их при прибытии. |
| `FalloutOld/Core/Misc/FOLD_Statics.cpp`<br>`FalloutOld/Core/Misc/FOLD_Statics.h` | убран ранее | FOLDStatics нормализует PIE-пути и запрашивает роль и группу своего мира. Рекурсия по Outer убрана. |
| `FalloutOld/Core/Misc/PlayerParty.cpp`<br>`FalloutOld/Core/Misc/PlayerParty.h` | убран ранее | FOLDParty хранит GUID группы. Выбор представления живёт на контроллере. |
| `FalloutOld/Core/Misc/PlayerView.cpp`<br>`FalloutOld/Core/Misc/PlayerView.h` | убран сейчас | AFOLDPlayerView создаётся локальным контроллером. Скорость задана в см/с, Tick включается на время поворота. |
| `FalloutOld/Core/Misc/ScreenInfo.cpp`<br>`FalloutOld/Core/Misc/ScreenInfo.h` | убран ранее | Размер и безопасная область вычисляются в игровом UI для текущего viewport. |
| `FalloutOld/Core/Misc/WorldTravelHandler.cpp`<br>`FalloutOld/Core/Misc/WorldTravelHandler.h` | убран сейчас | Заглушка перемещения по глобальной карте удалена. FOLDWorldMap выбирает маршрут, LevelTransitionSubsystem управляет переходом. |
| `FalloutOld/Core/WorldPresetSubsystem.cpp`<br>`FalloutOld/Core/WorldPresetSubsystem.h` | обновлён | Снимок карты всегда отделяет путешествующих членов отряда. Удалён неиспользуемый вариант записи группы в карту. |
| `FalloutOld/FalloutOld.Build.cs` | обновлён | Явные зависимости UBT. Slate и GameFeatures остаются приватными. |
| `FalloutOld/FalloutOld.cpp` | обновлён | Регистрация основного игрового модуля. Пустая обёртка CoreMinimal удалена. |
| `FalloutOld/FalloutOld.h` | убран сейчас | Регистрация основного игрового модуля. Пустая обёртка CoreMinimal удалена. |
| `FalloutOld/GameplayAbilities/Abilities/FOLD_GameplayAbility.cpp`<br>`FalloutOld/GameplayAbilities/Abilities/FOLD_GameplayAbility.h` | убран ранее | FOLDGameplayAbility и наборы способностей управляют активацией и выдачей GAS. |
| `FalloutOld/GameplayAbilities/Abilities/GameplayAbility_Interaction.cpp`<br>`FalloutOld/GameplayAbilities/Abilities/GameplayAbility_Interaction.h` | убран ранее | FOLDGameplayAbilityInteract использует FOLDInteraction для повторной проверки доступных действий. |
| `FalloutOld/GameplayAbilities/Abilities/GameplayAbility_MoveToLocation.cpp`<br>`FalloutOld/GameplayAbilities/Abilities/GameplayAbility_MoveToLocation.h` | убран ранее | FOLDGameplayAbilityMove выполняет план FOLDNavigationSubsystem. |
| `FalloutOld/GameplayAbilities/Attributes/ActionPointsAttributeSet.cpp`<br>`FalloutOld/GameplayAbilities/Attributes/ActionPointsAttributeSet.h` | убран ранее | FOLDActionPointSet владеет ресурсом в GAS. Траты проходят через общий расчёт стоимости. |
| `FalloutOld/GameplayAbilities/Attributes/HealthAttributeSet.cpp`<br>`FalloutOld/GameplayAbilities/Attributes/HealthAttributeSet.h` | убран ранее | FOLDHealthSet и FOLDHealthComponent сообщают о здоровье и смерти. |
| `FalloutOld/GameplayAbilities/FOLDAbilitySystemComponent.cpp`<br>`FalloutOld/GameplayAbilities/FOLDAbilitySystemComponent.h` | обновлён | Инициализация наборов без дублей, правила отмены по тегам, контекст действия и изменение здоровья через GE. |
| `FalloutOld/GameplayAbilities/GameplayEffect_SpentActionPoints.cpp`<br>`FalloutOld/GameplayAbilities/GameplayEffect_SpentActionPoints.h` | убран ранее | Единая проверка и списание ОД через FOLDAbilityCost. |
| `FalloutOld/GameplayAbilities/TaskCostInterface.cpp`<br>`FalloutOld/GameplayAbilities/TaskCostInterface.h` | убран ранее | Единая проверка и списание ОД через FOLDAbilityCost. |
| `FalloutOld/GameplayAbilities/Tasks/FOLDTaskBase.cpp`<br>`FalloutOld/GameplayAbilities/Tasks/FOLDTaskBase.h` | обновлён | Задача следит за своим MoveId, снимает слушателя и освобождает резерв пути при завершении. |
| `FalloutOld/GameplayAbilities/Tasks/GameplayTask_MoveToActor.cpp`<br>`FalloutOld/GameplayAbilities/Tasks/GameplayTask_MoveToActor.h` | убран ранее | FOLDTaskMoveToActor и FOLDTaskMoveToLocation задают цель общей задаче перемещения. |
| `FalloutOld/GameplayAbilities/Tasks/GameplayTask_MoveToLocation.cpp`<br>`FalloutOld/GameplayAbilities/Tasks/GameplayTask_MoveToLocation.h` | убран ранее | FOLDTaskMoveToActor и FOLDTaskMoveToLocation задают цель общей задаче перемещения. |
| `FalloutOld/GameplayActors/AActorBase.cpp`<br>`FalloutOld/GameplayActors/AActorBase.h` | убран ранее | FOLDActor оставляет ID и ASC. Пустая рассылка PostLoadInit и необслуживаемая коллекция тегов удалены. |
| `FalloutOld/GameplayActors/CharacterBase.cpp`<br>`FalloutOld/GameplayActors/CharacterBase.h` | убран ранее | FOLDCharacter использует компоненты представления и FOLDCharacterInstance. Убран пустой обработчик загрузки. |
| `FalloutOld/GameplayActors/CharacterTemplate.cpp`<br>`FalloutOld/GameplayActors/CharacterTemplate.h` | убран ранее | FOLDCharacterDefinition хранит данные, признаки и настройки тела в определении и фрагментах. |
| `FalloutOld/GameplayActors/Doors/DoorBase.cpp`<br>`FalloutOld/GameplayActors/Doors/DoorBase.h` | убран ранее | AFOLDGate выполняет проверку доступа, поворот, смещение и восстановление коллизии. Старые кривые сохранены как материалы. |
| `FalloutOld/GameplayActors/Doors/DoorBehaviourComponentBase.cpp`<br>`FalloutOld/GameplayActors/Doors/DoorBehaviourComponentBase.h` | убран ранее | AFOLDGate выполняет проверку доступа, поворот, смещение и восстановление коллизии. Старые кривые сохранены как материалы. |
| `FalloutOld/GameplayActors/Doors/DoorLocationCurveBehavior.cpp`<br>`FalloutOld/GameplayActors/Doors/DoorLocationCurveBehavior.h` | убран ранее | AFOLDGate выполняет проверку доступа, поворот, смещение и восстановление коллизии. Старые кривые сохранены как материалы. |
| `FalloutOld/GameplayActors/Doors/DoorRotationCurveBehaviour.cpp`<br>`FalloutOld/GameplayActors/Doors/DoorRotationCurveBehaviour.h` | убран ранее | AFOLDGate выполняет проверку доступа, поворот, смещение и восстановление коллизии. Старые кривые сохранены как материалы. |
| `FalloutOld/GameplayActors/GameplayDataObjectBase.cpp`<br>`FalloutOld/GameplayActors/GameplayDataObjectBase.h` | убран ранее | Пустой класс удалён. Определения и экземпляры разделены в FOLDEntity. |
| `FalloutOld/GameplayActors/IDComponent.cpp`<br>`FalloutOld/GameplayActors/IDComponent.h` | убран ранее | FOLDIdentityComponent связывает GUID с ролью текущего мира. |
| `FalloutOld/Mechanics/Attributes/Attribute.cpp`<br>`FalloutOld/Mechanics/Attributes/Attribute.h` | убран ранее | FOLDAttributes и FOLDSpecialSet. Состояние персонажа сохраняет FOLDProgression. |
| `FalloutOld/Mechanics/Attributes/AttributeListConfig.h` | убран сейчас | Второй путь инициализации удалён. Исходные значения выгружены через UE в ArtSource/Characters/PrototypeStats.json. |
| `FalloutOld/Mechanics/Attributes/AttributeModifier.cpp`<br>`FalloutOld/Mechanics/Attributes/AttributeModifier.h` | убран ранее | FOLDAttributes и FOLDSpecialSet. Состояние персонажа сохраняет FOLDProgression. |
| `FalloutOld/Mechanics/Attributes/AttributesListComponent.cpp`<br>`FalloutOld/Mechanics/Attributes/AttributesListComponent.h` | убран ранее | FOLDAttributes и FOLDSpecialSet. Состояние персонажа сохраняет FOLDProgression. |
| `FalloutOld/Mechanics/Health.cpp`<br>`FalloutOld/Mechanics/Health.h` | убран ранее | Параллельное здоровье удалено. Используются FOLDHealthSet и FOLDHealthEffects. |
| `FalloutOld/Mechanics/Interaction/Interactable.cpp`<br>`FalloutOld/Mechanics/Interaction/Interactable.h` | убран ранее | Интерфейс IFOLDInteractionTarget и общий запрос FOLDInteraction заменили единственный выбор действия. |
| `FalloutOld/Mechanics/Interaction/InteractableActorComponent.cpp`<br>`FalloutOld/Mechanics/Interaction/InteractableActorComponent.h` | обновлён | Компонент на персонаже и воротах предоставляет варианты взаимодействия и значок по умолчанию. |
| `FalloutOld/Mechanics/Skills/Skill.cpp`<br>`FalloutOld/Mechanics/Skills/Skill.h` | убран ранее | Правила навыков задаются FOLDProgressionSettings и FOLDProgression. Ранги NPC принадлежат определению. |
| `FalloutOld/Mechanics/Skills/SkillData.h` | убран сейчас | Второй путь инициализации удалён. Исходные значения выгружены через UE в ArtSource/Characters/PrototypeStats.json. |
| `FalloutOld/Mechanics/Skills/SkillListComponent.cpp`<br>`FalloutOld/Mechanics/Skills/SkillListComponent.h` | убран ранее | Правила навыков задаются FOLDProgressionSettings и FOLDProgression. Ранги NPC принадлежат определению. |
| `FalloutOld/Mechanics/Skills/SkillListConfig.h` | убран сейчас | Второй путь инициализации удалён. Исходные значения выгружены через UE в ArtSource/Characters/PrototypeStats.json. |
| `FalloutOld/Mechanics/Skills/SkillModificator.cpp`<br>`FalloutOld/Mechanics/Skills/SkillModificator.h` | убран ранее | Правила навыков задаются FOLDProgressionSettings и FOLDProgression. Ранги NPC принадлежат определению. |
| `FalloutOld/PlayerController/CursorContextComponent.cpp`<br>`FalloutOld/PlayerController/CursorContextComponent.h` | убран ранее | FOLDCursorComponent определяет цель и значок, снимает только собственный виджет у viewport. |
| `FalloutOld/PlayerController/CursorController.cpp`<br>`FalloutOld/PlayerController/CursorController.h` | убран сейчас | FOLDCursorComponent определяет цель и значок, снимает только собственный виджет у viewport. |
| `FalloutOld/PlayerController/FOLD_PlayerControllerBase.cpp`<br>`FalloutOld/PlayerController/FOLD_PlayerControllerBase.h` | убран ранее | FOLDPlayerController создаёт камеру и компоненты только для локального игрового опыта. |
| `FalloutOld/PlayerController/InputConfig.h` | обновлён | Тег действия служит ключом в DA_DefaultInputConfig. Убран поиск IA_Battle по имени. |
| `FalloutOld/PlayerController/PlayerControllerConfig.h` | обновлён | Настройки камеры и курсора принадлежат DA_ControllerConfig. Убрана настройка второго контроллера. |
| `FalloutOld/PlayerController/PlayerDefaultInputHandler.cpp`<br>`FalloutOld/PlayerController/PlayerDefaultInputHandler.h` | убран ранее | FOLDPlayerInputHandler привязывает шесть действий по тегам и учитывает блокировку CommonUI. |
| `FalloutOld/PlayerController/PlayerInputHandlerComponentBase.cpp`<br>`FalloutOld/PlayerController/PlayerInputHandlerComponentBase.h` | убран ранее | FOLDInputComponent запоминает подсистему и контекст Enhanced Input и снимает привязки при EndPlay. |
| `FalloutOld/SaveGame/FOLDGameplayActorData.h`<br>`FalloutOld/SaveGame/FOLDGameplayComponentData.h` | обновлён | Активная схема записей. Сохраняет классы, имена компонентов, режим создания и данные SaveGame. |
| `FalloutOld/SaveGame/FOLDSaveGame.cpp`<br>`FalloutOld/SaveGame/FOLDSaveGame.h` | обновлён | Миграции схем 1–6, проверка ссылок, CRC, неизменяемый входной буфер при чтении. |
| `FalloutOld/SaveGame/PersistentDataSubsystem.cpp`<br>`FalloutOld/SaveGame/PersistentDataSubsystem.h` | обновлён | Блокировка вложенных операций, проверка билета перехода, восстановление кампании с откатом и очисткой делегатов. |
| `FalloutOld/SaveGame/Serializer.cpp`<br>`FalloutOld/SaveGame/Serializer.h` | обновлён | Снимок одного UObject. Проверяет объект, публикует только готовые байты и проверяет конец записи. |
| `FalloutOld/SaveGame/StorableObject.cpp`<br>`FalloutOld/SaveGame/StorableObject.h` | убран ранее | Событие после публикации мира сохранено в Contracts/StorableObject.h. Реализует AFOLDGate. |
| `FalloutOld/SaveGame/WorldPreset.cpp` | убран ранее | Структура данных локации осталась в заголовке. Состав отряда хранится отдельно. |
| `FalloutOld/SaveGame/WorldPreset.h` | обновлён | Структура данных локации осталась в заголовке. Состав отряда хранится отдельно. |
| `FalloutOld/Travel/LevelTransitionSubsystem.cpp`<br>`FalloutOld/Travel/LevelTransitionSubsystem.h` | обновлён | Проверяет режим, разговор, готовность карты и состояние сохранения. Отменяет маршрут при сбое. |
| `FalloutOld/Travel/PlayerSpawnZone.cpp`<br>`FalloutOld/Travel/PlayerSpawnZone.h` | убран ранее | FOLDPartyArrival выбирает места для всей группы. |
| `FalloutOld/Travel/TravelTriggerBase.cpp`<br>`FalloutOld/Travel/TravelTriggerBase.h` | убран ранее | Станции и карта мира запрашивают TravelTo с ролью прибытия и временем. |
| `FalloutOld/UI/HUDBase.cpp`<br>`FalloutOld/UI/HUDBase.h` | убран ранее | FOLDHUD и PrimaryGameLayout владеют HUD и точками UIExtension. |
| `FalloutOld/UI/PartySidePanel/CharacterPortraitView.cpp`<br>`FalloutOld/UI/PartySidePanel/CharacterPortraitView.h` | убран ранее | Портреты и выбор отряда используют действующие PartyScreen, HUD и FOLDSelectionComponent. |
| `FalloutOld/UI/PartySidePanel/CharacterPortraitViewModel.cpp`<br>`FalloutOld/UI/PartySidePanel/CharacterPortraitViewModel.h` | убран ранее | Портреты и выбор отряда используют действующие PartyScreen, HUD и FOLDSelectionComponent. |
| `FalloutOld/UI/PartySidePanel/PartyView.cpp`<br>`FalloutOld/UI/PartySidePanel/PartyView.h` | убран ранее | Портреты и выбор отряда используют действующие PartyScreen, HUD и FOLDSelectionComponent. |
| `FalloutOld/UI/PartySidePanel/PartyViewModel.cpp`<br>`FalloutOld/UI/PartySidePanel/PartyViewModel.h` | убран ранее | Портреты и выбор отряда используют действующие PartyScreen, HUD и FOLDSelectionComponent. |
| `FalloutOld/UI/PawnShortInfo.cpp`<br>`FalloutOld/UI/PawnShortInfo.h`<br>`FalloutOld/UI/WidgetCharacterSheet.cpp` | убран ранее | Показатели берутся из FOLDPresentation и актуального листа персонажа. |
| `FalloutOld/UI/WidgetCharacterSheet.h` | убран ранее | Показатели берутся из FOLDPresentation и актуального листа персонажа. |
| `FalloutOld/UI/WidgetCursor.cpp`<br>`FalloutOld/UI/WidgetCursor.h` | обновлён | WBP_Cursor сохраняет имя cursorImage. Ссылка UImage переведена на TObjectPtr. |
| `FalloutOldEditor.Target.cs` | обновлён | Цель Editor V7 подключает FOLDEditor и FOLDDialogueEditor отдельно от игры. |
| `GridNavigation/GridNavigation.Build.cs` | убран ранее | Самостоятельный GridNavigation удалён. Модули игры больше не зависят от него. |
| `GridNavigation/Private/FNavGraph.cpp`<br>`GridNavigation/Private/FNavGraphEdge.cpp` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Private/FNavPath.cpp`<br>`GridNavigation/Private/FNavPathQuery.cpp` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Private/FNavVertexData.cpp`<br>`GridNavigation/Private/GraphBuilder.cpp` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Private/GridActor.cpp` | убран ранее | Навигация текущего мира, коллизии UE и задачи перемещения заменяют вспомогательных акторов прототипа. |
| `GridNavigation/Private/GridNavigationModule.cpp` | убран ранее | Самостоятельный GridNavigation удалён. Модули игры больше не зависят от него. |
| `GridNavigation/Private/GridNavigationSubsystem.cpp` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Private/Movement.cpp`<br>`GridNavigation/Private/NavObstacleHandler.cpp` | убран ранее | Навигация текущего мира, коллизии UE и задачи перемещения заменяют вспомогательных акторов прототипа. |
| `GridNavigation/Private/NavTargetActor.cpp` | убран ранее | Навигация текущего мира, коллизии UE и задачи перемещения заменяют вспомогательных акторов прототипа. |
| `GridNavigation/Private/PathBuilder.cpp`<br>`GridNavigation/Public/FNavGraph.h`<br>`GridNavigation/Public/FNavGraphEdge.h` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Public/FNavPath.h`<br>`GridNavigation/Public/FNavPathQuery.h`<br>`GridNavigation/Public/FNavVertexData.h` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Public/GraphBuilder.h` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Public/GridActor.h` | убран ранее | Навигация текущего мира, коллизии UE и задачи перемещения заменяют вспомогательных акторов прототипа. |
| `GridNavigation/Public/GridNavigationModule.h` | убран ранее | Самостоятельный GridNavigation удалён. Модули игры больше не зависят от него. |
| `GridNavigation/Public/GridNavigationSubsystem.h` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
| `GridNavigation/Public/Movement.h`<br>`GridNavigation/Public/NavObstacleHandler.h`<br>`GridNavigation/Public/NavTargetActor.h` | убран ранее | Навигация текущего мира, коллизии UE и задачи перемещения заменяют вспомогательных акторов прототипа. |
| `GridNavigation/Public/PathBuilder.h` | убран ранее | FOLDGridPath и FOLDNavigationSubsystem строят план. Бронирование ведёт FOLDGridReservations. |
