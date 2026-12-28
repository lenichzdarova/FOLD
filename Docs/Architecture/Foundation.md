# FOLD · Первый запуск и настройка карты

## Запуск из чистой копии

Установите зависимости проекта для UE 5.8 и закройте запущенный редактор. Из корня FOLD выполните в PowerShell

```powershell
python Tools/Verify.py --ue "F:\Unreal Engine 5\UE_5.8"
```

Скрипт собирает FalloutOldEditor, запускает командлет FOLDFoundation, открывает сохранённые пакеты в отдельном процессе с -ValidateOnly и запускает тесты FOLD. Параметр --setup-only пропускает тесты. Параметр --validate-only запрещает генерацию. Tools/Build.bat выполняет подготовку перед упаковкой.

Корневой DA_FOLDGameData и карты L_FOLDRange, L_FOLDSettlement и L_FOLDDepot уже в Git. При стандартной конфигурации FOLDEditor запускает генерацию при обычном открытии редактора, если отсутствует хотя бы один из этих четырёх пакетов. Запуск игры без редактора требует подготовленных пакетов. Ошибки ищите в Output Log по LogFOLDFoundation. В режиме -unattended генерация выполняется только по явной команде.

Генератор создаёт отсутствующие файлы. Сначала он готовит зависимости GameData и сам GameData, затем тестовые ассеты и уровни. Существующие пакеты читаются без перезаписи. При конфликте класса или редиректоре инструмент сообщает путь. Если удалён отдельный ассет, повторите --setup-only. Отредактированные связи нужно проверять отдельно. Храните созданные .uasset в системе контроля версий вместе с авторскими изменениями.

## Стартовый набор

| Ассет | Назначение |
| --- | --- |
| /Game/Core/DA_FOLDGameData | Default Experience, карта начала игры и привязки карт |
| /Game/Core/Experiences/EXP_Default | Кампания и свободное движение при запуске |
| /Game/Core/Experiences/EXP_TestGameplay | Независимая точка настройки экспериментов с игровыми механиками |
| /Game/Core/Experiences/EXP_TestCombat | Сразу включена сетка. Для ходов нужно запустить столкновение |
| /Game/Core/Experiences/EXP_MainMenu | Экран CommonUI с кнопками начала игры и выхода. Кампания и игровой ввод выключены |
| /Game/Characters/AbilitySets/AS_CharacterBase | Движение и взаимодействие для всех участников игровых сценариев |
| /Game/Characters/Definitions/DA_Player | Стартовые характеристики героя, у которого нет своего Template |

Игровые сценарии используют существующий /Game/Data/DA_ControllerConfig с Enhanced Input. UFOLDHUDLayout предоставляет точки Party, Status, Actions и Notices. Уведомления подключены через HUD Widgets. Сценарий меню открывает UFOLDStartMenu в UI.Layer.Menu. Изменяемые данные персонажа остаются в UFOLDCharacterInstance. Роль PawnData для героя выполняет UFOLDCharacterDefinition, а ввод и интерфейс принадлежат сценарию.

## Новая карта

1. Создайте уровень. Оставьте GameMode Override пустым. В World Settings → FOLD → Experience назначьте сценарий или оставьте поле пустым для EXP_Default. Для ранее сохранённой карты с обычным WorldSettings используйте Map Experiences в DA_FOLDGameData. [Порядок выбора](../Architecture.md#как-выбрать-сценарий).
2. Добавьте поверхность с коллизией и NavMeshBoundsVolume. Поставьте BP_DefaultCharacter на доступное место, включите Auto Possess AI для размещённых персонажей и задайте тег Actors.Player в компоненте идентичности ровно одному герою. Управление игрока идёт через камеру и команды, героем владеет AIController.
3. Для особого персонажа задайте Template. Приоритет имеют существующий экземпляр с его GUID и явно заданный шаблон. Default Player Definition применяется только при первичном создании героя без Template.
4. Для своих механик скопируйте игровой сценарий, настройте Character Ability Sets, HUD Widgets и Required Assets. Для действий после старта подпишитесь на OnReady или CallOrRegisterOnReady. Готовность отдельного актора обозначает GameplayReady.
5. Для отдельной стартовой карты меню создайте пустой уровень без акторов кампании и назначьте EXP_MainMenu. New Game Map должна вести на игровой уровень. Кнопка начала игры открывает его без параметров меню. В свежей сессии первая карта кампании создаёт GUID и группу. Существующее прохождение в том же GameInstance автоматически не сбрасывается.

## Приёмка в PIE

По умолчанию редактор и игра открывают TestVillageEntrance. В консоли поочерёдно проверьте

```text
open /Game/Maps/TestVillageEntrance?Experience=EXP_TestGameplay
open /Game/Maps/TestVillageEntrance?Experience=EXP_TestCombat
open /Game/Maps/Transition?Experience=EXP_MainMenu
```

Проверьте движение, взаимодействие, переключение по Enter, отсутствие второго HUD и один сигнал Ready на мир. В боевом сценарии герой должен занять ближайший доступный центр. В меню проверьте фокус, клик и переход в TestVillageEntrance. В отдельной копии карты проверьте приоритет URL над World Settings. Неизвестное имя Experience должно выдавать ошибку загрузки.
