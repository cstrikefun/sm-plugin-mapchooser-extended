# MapChooser Extended

Advanced Automated Map Voting with Extensions

## Настройка голосования по режимам

При `mce_mode_vote 1` плагин проверяет номинации перед голосованием в конце карты, по RTV и по `sm_mapvote`. Игроки могут открыть полный список групп через `!modes` и предложить карту через `!nominate`.

| Игроков на MultiMod | Действительные номинации | Голосование при настройках MultiMod |
|---|---|---|
| 0–12 | Нет | До 6 доступных карт Public. |
| 0–12 | Есть | До 3 номинаций из любых режимов со знаком ★, остальные места занимает Public. |
| 13 и больше | Нет | До 5 режимов. Public идёт первым, если доступен. Затем до 4 карт победившего режима. |
| 13 и больше | Есть | До 3 номинаций со знаком ★, остальные места занимает Public. |

В `!nominate` и `!modes` открывается полный список групп по страницам. Public, Aim и AWP идут первыми. Разделение Aim и AWP в меню не меняет группы голосования. Поиск по имени охватывает все категории. Внутри Public используется стандартная сортировка карт. Свободные места заполняются случайно из доступных карт Public без повторений. Обычная и сезонная версии одной карты с распознаваемыми суффиксами занимают одно место. При `mce_novote 1` и нуле голосов выбирается случайная доступная карта Public. Статистика популярности не собирается.

Для обновления установите оба плагина вместе с каталогом.

Плагин считает подключённых людей, включая зрителей. Боты в онлайн не входят. Порог и группу для своего сервера можно задать внутри `MultimodModes` по этому образцу.

```cfg
"_low_population"
{
    "mode_vote_min_players" "13"
    "vote_group"            "Public"
}
```

Ниже порога `mce_nomination_ballot_size` задаёт общее число карт, а `mce_nomination_slots` ограничивает число номинаций. Свободные места заполняются только из `vote_group`, даже при другом значении `mce_random_alternatives` или `mce_alternative_scope`. Если подходящих карт мало, меню будет короче. Если не подходит ни одна карта группы и нет действительных номинаций, плагин переходит к обычному выбору режима. Без секции `_low_population` при любом онлайне действует обычный порядок голосования, заданный `mce_nominations_first`.

### Частота показа режимов

В каталоге сервера добавьте секцию `_vote_groups` внутри `MultimodModes`. Ключ — название группы из `vote_group` или название самостоятельного режима из `name`. В MultiMod редактируйте [готовую таблицу групп](addons/sourcemod/configs/mapchooser_extended/multimod_modes.cfg).

```cfg
"_vote_groups"
{
    "Public" { "always" "1"  "weight" "5" }
    "MiniGames"       { "weight" "3" }
    "Surf"            { "weight" "2" }
    "Maniac"          { "weight" "2" }
}
```

- `always 1` гарантирует место, пока у режима есть подходящая карта. Если таких групп задано больше, чем мест, MCE пишет предупреждение и берёт доступные гарантированные группы в порядке объявления типов в каталоге.
- `weight` — целое от 0 до 1000, по умолчанию 1. После гарантированных пунктов оставшиеся места разыгрываются пропорционально весам доступных групп, без повторений. Например, при одном свободном месте и двух кандидатах с весами 4 и 2 шансы равны ⅔ и ⅓. Количество карт в группе и число входящих типов на жеребьёвку не влияют.
- `weight 0` убирает группу из случайной выборки. Её карты по-прежнему можно номинировать. Чтобы гарантированная группа перестала появляться, также уберите `always 1`. Группы, пропущенные в таблице, участвуют с весом 1.
- Все игроки получают один набор вариантов на голосование. Вес управляет присутствием в списке. Каждый отданный игроком голос учитывается обычным способом.

### Размер меню и номинации

Настройки сервера находятся в `cfg/sourcemod/mapchooser_extended.cfg`.

| Переменная | По умолчанию | Назначение |
|---|---:|---|
| `mce_mode_choices` | 5 | Максимум режимов в бюллетене, включая гарантированные. |
| `mce_maps_per_mode` | 4 | Максимум карт после победы режима. |
| `mce_nominations_first` | 1 | С действительной номинацией сразу открыть карты. При 0 сначала голосуют за режим, если онлайн допускает выбор режима. |
| `mce_nomination_slots` | 3 | Сколько разных номинированных карт поставить в начало прямого голосования. |
| `mce_nomination_ballot_size` | 6 | Сколько карт показывать при автоматическом заполнении. Продление и служебные клавиши считаются отдельно. |
| `mce_random_alternatives` | -1 | При −1 случайные карты занимают оставшиеся места. Целое от 0 задаёт фиксированное число альтернатив независимо от размера меню. Значение 0 оставляет только номинации. |
| `mce_alternative_scope` | 0 | 0 — альтернативы из всей подходящей ротации, 1 — только из групп с действительными номинациями. |

В каталоге MultiMod группа Public выбрана в `_low_population.vote_group`. При любом онлайне прямое голосование дополняется только её картами до `mce_nomination_ballot_size`. Параметры `mce_random_alternatives` и `mce_alternative_scope` для этого сценария игнорируются. При нехватке доступных карт меню будет короче.

Номинации, сделанные от имени сервера, получают приоритет. При `mce_nomination_votes 1` дальше учитывается число поддержавших, затем время первой действующей номинации. Если последний сторонник снял номинацию, повторная заявка получает новую очередь. При 0 у карты один номинатор. При прямом голосовании лимит мест применяется к бюллетеню. Номинированная карта занимает одну строку и сохраняет место перед альтернативами при включённом персональном перемешивании. Если последняя номинация отпала, применяется правило для текущего онлайна без номинаций.

Служебные клавиши и продление подчиняются настройкам MCE. Единственная доступная карта выбирается автоматически, когда в меню нет продления. При ничьей по режимам плагин выбирает одного из лидеров жеребьёвкой. Для карт действуют обычные настройки повторного голосования. Внешний плагин может передать свой явный список карт.

### Свой каталог на другом сервере

1. Скопируйте [modes.example.cfg](addons/sourcemod/configs/mapchooser_extended/modes.example.cfg) в `addons/sourcemod/configs/mapchooser_extended/server_modes.cfg`. В копии можно заменить все режимы своими. Имя каждой секции произвольно и должно быть уникальным.
2. Укажите файл в `cfg/sourcemod/mapchooser_extended.cfg`. Путь задаётся относительно папки SourceMod. Если несколько серверов используют общий конфиг плагина, путь можно указать в индивидуальном `cfg/server.cfg`. Если строка есть в обоих файлах, значение из конфига плагина применяется последним.

   ```cfg
   mce_mode_vote 1
   mce_mode_catalog "configs/mapchooser_extended/server_modes.cfg"
   ```

3. Добавьте игровые карты в список SourceMod для `mapchooser` (обычно `mapcyclefile`). При следующем запуске карты плагин прочитает каталог. Проверьте результат через `!modes` или `sm_showmapcfg <карта>` в консоли. Последняя команда показывает группу, её действующий вес и гарантированное место, тип карты и минимум игроков.

| Поле секции | Что задаёт |
|---|---|
| `name` | Обязательное название типа, видимое игрокам. |
| `vote_group` | Необязательное название пункта первого голосования. Укажите одинаковое значение у нескольких типов, чтобы объединить их. Если поле пропущено, тип получает отдельный пункт с названием из `name`. |
| `maps` | Секция точных имён из ротации без расширения BSP, например `"de_dust2" "1"`. |
| `profiles` | Пути игровых профилей, например `"modes/surf_skill.cfg" "1"`. Учитывается прямой `exec` в индивидуальном cfg карты. |
| `prefixes` | Секция начал имён, например `"dm_" "1"`. Новая установленная карта с таким префиксом попадёт в группу после добавления в ротацию. |
| `min_players` | Минимум людей для карт типа, включая зрителей. По умолчанию 0. |
| `enabled` | По умолчанию 1. Значение 0 пропускает весь тип, после чего к его картам применяются остальные активные правила. |
| `fallback` | Значение 1 назначает этот тип оставшимся картам. Можно опустить, если в голосование должны попадать только явно размеченные карты. |

Порядок правил: точное имя, явная метка типа в cfg, однозначный профиль cfg, самый длинный префикс, затем `fallback`. Например, в готовом образце `dm_duel_rooftop` попадёт в Duel, `dm_station` — в Deathmatch, а `de_dust2` — в Retakes. В секциях `maps` и `prefixes` участвуют только записи со значением 1. Правила проверяются по полному имени карты из ротации без учёта регистра ASCII. Для карт в подкаталоге включите его в префикс, например `custom/dm_`. При повторе одного точного имени, префикса или резервного типа используется первое активное объявление в порядке файла.

Для новой карты можно добавить отдельной строкой комментарий `// mce_type mg_skill` в её индивидуальный cfg. Здесь `mg_skill` — идентификатор секции каталога. Плагин читает `<имя карты>.cfg` на старте карты из `mce_mode_mapconfigs` (по умолчанию `cfg/sourcemod/mapconfigs`, задаётся относительно папки игры). Пустое значение отключает этот источник. Для имени карты с путём действуют правила самого каталога. Неизвестная или противоречивая явная метка отправляет карту на проверку. `sm_showmapcfg <карта>` показывает источник решения. Администратор может выполнить `sm_mce_unclassified` для списка играбельных карт без классификации, с резервным типом или конфликтом правил.

Если классифицирована часть ротации и резервный тип не задан, голосование по режимам предлагает только классифицированные карты. Если подходящих установленных карт нет вовсе, работает обычное голосование MapChooser. Так же работают `mce_mode_vote 0` и пустой путь `mce_mode_catalog ""`. Каталог управляет выбором карт. Игровую логику выбранного режима обеспечивают плагины и настройки сервера.

### Как добавить карту Bhop

Установите, например, `maps/bhop_newmap.bsp` и добавьте `bhop_newmap` в список карт `mapchooser` (в MultiMod это `cfg/mapcycle.txt`). При следующей загрузке карты MCE применит префикс `bhop_` и покажет её в `Bhop / KZ`. Достаточно обычного серверного конфига Bhop. Для нестандартного имени можно задать `// mce_type bhop` в индивидуальном cfg карты. Проверить группу, тип и источник правила можно командой `sm_showmapcfg bhop_newmap`.

Тир сложности указывается отдельно в `addons/sourcemod/configs/mapchooser_extended.cfg`. Если карте назначен тир 3, у её названия отображается `[T3]`. Карта без оценки тоже доступна для номинации. [Тиры и разметка карт MultiMod](docs/multimod-catalog.md)

### Профиль MultiMod

По умолчанию `mce_mode_catalog` указывает на `configs/mapchooser_extended/multimod_modes.cfg`. Порог выбора режима — 13 игроков. В выборе режимов `Public` получает гарантированное место и вес 5. Вес 4 у 35HP. Вес 3 у MiniGames, Surf Combat, DeathRun, Football, MG Course и Surf RPG. Вес 2 у Surf, Bhop / KZ, Maniac, Co-op, HNS, Prop Hunt и Jail. Установленные карты входят в голосование только через разрешённую ротацию и обычные проверки доступности. [Разметка карт и источники](docs/multimod-catalog.md)

# Configuration
## mapchooser_extended.cfg
```
"mapchooser_extended"
{
    "_groups"
    {
        "1" // Numbers start from 1 to infinity, but make sure ordering is correct
        {
            "_name" "Final Fantasy" // Group name (optional)
            "_max" "1" // Maximum 1 consecutive map from this group
            "_cooldown" "10" // Shared cooldown for all maps in this group (cvar: mce_sharedcd_mode)
            "_cooldown_time" "60" // Same as `"CooldownTime"` but this is for groups. Supported formats: "30m", "2h", "1h30m", "2h15m30s", "60" (defaults to minutes)
            "ze_ffvii_mako_reactor_v2_2" {}
            "ze_ffvii_mako_reactor_v3_1" {}
            "ze_ffvii_mako_reactor_v5_3" {}
            "ze_ffvii_mako_reactor_v6_b08" {}
        }
        "2" // Wanderers
        {
            "_name" "Wanderers marathon"
            "_max" "2"
            "_cooldown" "44"
            "_cooldown_time" "12h"
            "ze_ffxiv_wanderers_palace_css" {}
            "ze_ffxiv_wanderers_palace_v4_5s" {}
            "ze_ffxiv_wanderers_palace_v5_2f" {}
            "ze_ffxiv_wanderers_palace_v6css" {}
        }
    }
    "_tiers"
    {
        "1"
        {
            "_name" "Easy"
        }
        "2"
        {
            "_name" "Medium"
        }
        "3"
        {
            "_name" "Hard"
        }
    }
    "example_map"
    {
        "Tier"          "3" // Tier index from the "_tiers" section above
        "MinTime"       "1800" // Minimum server time to allow nomination (example: map can be nominated after 18:00 server time)
        "MaxTime"       "2300" // Maximum server time to allow nomination (example: map cannot be nominated after 23:00 server time)
        "MinPlayers"    "25" // Minimum players required to allow nomination (example: map can be nominated with 25+ players)
        "MaxPlayers"    "50" // Maximum players allowed to keep nomination available (example: map cannot be nominated with 50+ players)
        "CooldownTime"  "24h" // Map cooldown by time (example: after this map is played, wait 24h before it can be nominated again)
        "Cooldown"      "20" // Map cooldown by map count (example: after this map is played, play 20 maps before it can be nominated again)
        "VIP"           "1" // Map can only be nominated by VIPs
        "Admin"         "1" // Map can only be nominated by Admins
        "Leader"        "1" // Map can only be nominated by Leaders
        "Extends"       "3" // Number of extends available, overrides mce_extend (also when mce_extend is 0)
        "ExtendTime"    "15" // Duration of an extend in minutes
        "ExtendRound"   "3" // Number of rounds to extend
        "ExtendFrag"    "100" // Number of frags to extend
        "TimeLimit"     "20" // Time in minutes to enforce map time (mp_timelimit)
    }
}
```

# Cvars and Commands
## MapChooser Extended:
### Cvars
- mce_version (default: plugin version) - MapChooser Extended Version.
- mce_force_lowercase (default: 1) - Force lowercase map names.
- mce_endvote (default: 1) - Specifies if MapChooser should run an end of map vote.
- mce_endmap_info (default: 1) - Print a nextmap message at map end.
- mce_hud_channel (default: 1) - Channel for HUD messages.
- mce_starttime (default: 10) - Specifies when to start the vote based on time remaining.
- mce_random_starttime (default: 30.0) - Max random delay added to vote start timer (seconds).
- mce_startround (default: 2) - Specifies when to start the vote based on rounds remaining.
- mce_startfrags (default: 5) - Specifies when to start the vote based on frags remaining.
- mce_extend_timestep (default: 15) - Extra minutes added per extension.
- mce_extend_roundstep (default: 5) - Extra rounds added per extension.
- mce_extend_fragstep (default: 10) - Extra frags added per extension.
- mce_exclude (default: 5) - Number of past maps to exclude from votes.
- mce_exclude_time (default: 5h) - Duration map is excluded from votes.
- mce_include (default: 5) - Number of maps included in the vote.
- mce_include_reserved (default: 2) - Number of private/random maps included in vote.
- mce_novote (default: 1) - Pick a map if no votes are received.
- mce_extend (default: 0) - Number of extensions allowed each map. A map with an `"Extends"` key in its section uses that value instead, even when this is 0.
- mce_dontchange (default: 1) - Add a "Don't Change" option to early votes.
- mce_voteduration (default: 20) - Vote duration in seconds.
- mce_count_bots (default: 1) - Count bots for MinPlayers/MaxPlayers checks.
- mce_runoff (default: 1) - Hold runoff vote if winner is below threshold.
- mce_runoffpercent (default: 50) - Minimum winning percent before runoff.
- mce_blockslots (default: 0) - Block slots to prevent accidental votes.
- mce_maxrunoffs (default: 1) - Number of runoff votes allowed each map.
- mce_start_percent (default: 35) - Vote start threshold based on percent.
- mce_start_percent_enable (default: 0) - Enable percentage-based vote start.
- mce_warningtime (default: 15.0) - Warning time in seconds.
- mce_runoffvotewarningtime (default: 5.0) - Runoff warning time in seconds.
- mce_menustyle (default: 0) - Vote menu style.
- mce_warningtimerlocation (default: 0) - Warning timer location (0 HintBox, 1 Center, 2 Chat).
- mce_markcustommaps (default: 1) - Mark custom maps in vote list.
- mce_extendposition (default: 0) - Position of Extend/Don't Change options.
- mce_randomizeorder (default: 0) - Randomize vote map order.
- mce_hidetimer (default: 0) - Hide warning timer.
- mce_addnovote (default: 1) - Add "No Vote" option to vote menu.
- mce_shuffle_per_client (default: 1) - Shuffle vote menu per client.
- mce_no_restriction_timeframe_enable (default: 1) - Disable nomination restrictions during timeframe.
- mce_no_restriction_timeframe_mintime (default: 0100) - Start of unrestricted timeframe (HHMM).
- mce_no_restriction_timeframe_maxtime (default: 0700) - End of unrestricted timeframe (HHMM). Both the start and end minutes are part of the timeframe; an end lower than the start goes past midnight (`2200` / `0600`), the same value for both is a single minute.
- mce_locknominationswarning (default: 1) - Lock nominations when vote warning starts.
- mce_locknominations_timer (default: 15.0) - Unlock nominations delay after vote (seconds).
- mce_shownominator (default: 1) - Show who nominated winning map.
- mce_sharedcd_mode (default: 2) - How the `_cooldown` / `_cooldown_time` of a group are applied to the maps of the group when one of them starts:
  - 0: each map gets its own `Cooldown` / `CooldownTime`.
  - 1: set or replace. A group cooldown can shorten a longer cooldown that a map already has (for example the 24h `CooldownTime` of a map played recently).
  - 2: only if it is longer than the cooldown the map already has.

  At map end, the map that was played gets its own `Cooldown` / `CooldownTime`, unless the cooldown it already has (from its group, for example) is longer.

  The default was 1 before 1.14.5. `cfg/sourcemod/mapchooser_extended.cfg` keeps the value it was created with, so existing servers stay on 1 until it is changed there.
- mce_cooldown_mode (default: 0) - Cooldown evaluation mode.
- mce_showmaptier_in_chat (default: 1) - Show map tier name in chat.
- mce_nomination_votes (default: 0) - Nomination votes: several players can nominate the same map.
  - 0: one nomination per map, and once `mce_include` maps are nominated nobody else can nominate.
  - 1: a player can nominate a map that someone else already nominated, which adds their vote to it. Each player still has one nomination, and changing it moves their vote. Any number of maps can be nominated. When the vote starts, admin nominations (`sm_nominate_addmap`) go in first, then the maps nominated by the most players fill the `mce_include` slots. If maps are tied for the last slots, the ones that go in are drawn at random. `sm_nomlist` and the nomination menu show how many votes each map has.

  Groups (`_max`) count each nominated map once, however many votes it has, and voting for a map that is already nominated is not refused because of its group. `GetNominatedMapList()` returns one entry per nomination when an owner list is passed, so a map can appear several times. Without an owner list it returns each map once.
### Commands
#### Public
- sm_extends, sm_extendsleft - Shows how many extends are left on the current map.
- sm_showmapcfg, sm_showmapconfig - Shows all config information about the map.
- sm_mcversion, sm_mceversion - Print current MapChooser version.
#### Admin
- mce_reload_maplist - Reload the official map list file.
- sm_mapvote - Forces MapChooser to attempt to run a map vote now.
- sm_setnextmap - Set the next map.
## Nominations Extended:

Персональные запреты вынесены в отдельный модуль `nominations_restrict.smx`. В архиве он лежит в `plugins/disabled`. Для установки перенесите его в каталог плагинов перед запуском сервера. Для работы только с внешним провайдером оставьте модуль отключённым. Основной плагин вызывает `OnClientNominate(client, map)` для меню и команд игрока. Ответ `Plugin_Handled` или `Plugin_Stop` отклоняет номинацию. Административное добавление карты остаётся отдельной командой.

Только `nominations_restrict.sp` определяет `RESTRICT_INTERNAL` и подключает команды, таймер и сохранение персональных запретов. Основной плагин не читает и не перезаписывает эти записи. Запись `0:0` игнорируется.

### Cvars
- ne_version (default: plugin version) - Nominations Extended Version.
- sm_nominate_excludeold (default: 1) - Exclude maps currently excluded by MapChooser.
- sm_nominate_excludecurrent (default: 1) - Exclude current map from nominations.
- sm_nominate_initialdelay (default: 60.0) - Delay before first nomination is allowed (seconds).
- sm_nominate_delay (default: 3.0) - Delay between nominations (seconds).
- sm_nominate_vip_timeframe (default: 1) - Enable VIP-only nomination timeframe.
- sm_nominate_vip_timeframe_mintime (default: 1800) - VIP timeframe start (HHMM).
- sm_nominate_vip_timeframe_maxtime (default: 2200) - VIP timeframe end (HHMM).
- sm_nominate_max_ban_time (default: 10080) - Maximum nomban duration (minutes, non-rcon+). (nominations_restrict.smx only)
### Commands
#### Public
- sm_nom, sm_nominate - Nominate a map.
- sm_noms, sm_nomlist - List nominated maps.
- sm_unnominate, sm_unnom - Remove your nomination.
- sm_nomstatus - Show a player's current nomination-ban status. (nominations_restrict.smx only)
#### Admin
- sm_nominate_force_lock - Force lock nominations.
- sm_nominate_force_unlock - Force unlock nominations.
- sm_nominate_addmap - Forces a map to be on the next mapvote.
- sm_nominate_removemap - Removes a map from Nominations.
- sm_nominate_exclude <mapname> [cooldown] [mode] - Forces a map to be inserted into the recently played maps. Effectively blocking the map from being nominated.
- sm_nominate_exclude_time <mapname> [time] [mode] - Same with a time cooldown (`2h`, `1h30m`, `45m`...).

  `mode`: 0 = the map's own `Cooldown` / `CooldownTime` from the config (default without a cooldown), 1 = set or replace (default when a cooldown is given), 2 = only if longer than the cooldown the map already has.
- sm_nomban - Ban a client from nominating. (nominations_restrict.smx only)
- sm_nombanlist - View a list of nomination-banned clients. (nominations_restrict.smx only)
- sm_unnomban, sm_nomunban, sm_unomban - Unban a client from nominating. (nominations_restrict.smx only)
## Rock The Vote Extended:
### Cvars
- sm_rtv_needed (default: 0.65) - Percentage of Steam players added to RTV calculation.
- sm_rtv_needed_nosteam (default: 0.45) - Percentage of No-Steam players added to RTV calculation.
- sm_rtv_minplayers (default: 0) - Number of players required before RTV is enabled.
- sm_rtv_initialdelay (default: 30.0) - Time in seconds before first RTV can be held.
- sm_rtv_interval (default: 240.0) - Time in seconds after a failed RTV before another can be held.
- sm_rtv_changetime (default: 0) - Map change timing after successful RTV (0 Instant, 1 RoundEnd, 2 MapEnd).
- sm_rtv_postvoteaction (default: 0) - RTV behavior after a map vote has completed.
- sm_rtv_autodisable (default: 0) - Automatically disable RTV when map time is over.
- sm_rtv_afk_time (default: 180) - AFK time in seconds after which a player is not counted in RTV ratio.
- sm_rtv_eligibility_query (default: 0) - Only clients that answered a cvar query sent on connect can RTV (blocks fake clients that never answer). The query is sent again every `sm_rtv_eligibility_query_retry` seconds. The answer is shown in the refusal log.
- sm_rtv_eligibility_query_retry (default: 10) - Time in seconds before the cvar query is sent again to a client that did not answer.
- sm_rtv_eligibility_time (default: 0) - Time in seconds a client must be connected (GetClientTime, kept across map changes) before being able to RTV.
- sm_rtv_eligibility_distance (default: 0) - Distance in units a client must walk, alive on a team and pressing movement keys, before being able to RTV. Teleports, trains and pushes do not count.
- sm_rtv_eligibility_distance_per_map (default: 1) - 1: the distance must be walked again on each map (a player who was eligible on a previous map stays counted in the RTV ratio but cannot RTV before moving again). 0: the distance is kept until disconnect.
- sm_rtv_eligibility_log_interval (default: 60) - Minimum time in seconds between two logs of a refused RTV for the same client (0 logs every refusal).

  With every eligibility cvar at 0 (default) nothing changes. Otherwise a player that does not meet them yet cannot RTV and is not counted in the RTV ratio, like an AFK player. Once all are met the player stays eligible until disconnect, or until the next map with `sm_rtv_eligibility_distance_per_map 1` (a player who played then moved to spectator can still RTV on that map). Admins with the `sm_rtv_eligibility_bypass` override (default flag: `b`, generic) are always eligible.
  `AutoExecConfig` does not add new cvars to an existing `cfg/sourcemod/rtv.cfg`: add them by hand.
### Commands
#### Public
- sm_rtv - Vote to change the map.
#### Admin
- sm_forcertv - Force an RTV vote.
- sm_disablertv - Disable the RTV command.
- sm_enablertv - Enable the RTV command.
- sm_debugrtv - Check the current RTV calculation.

## Credits
- Powerlord
- Zuko
- Alliedmodders LLC
- Botox
- zaCade
- neon
- maxime1907
- .Rushaway
- tilgep
- notkoen
- JMorell
- tokKurumi
- lameskydiver
- TR1D
- Vauff
- Snowy
