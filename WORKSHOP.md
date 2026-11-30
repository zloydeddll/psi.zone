# Psi Zone в Мастерской Steam

- **Title**: `Psi Zone — psi fields, phantoms, psi helmet`
- **Tags**: `Items`, `Scripts`, `Server`
- **Required Items**: VPPAdminTools (и Community Framework)
- **Preview**: `workshop/preview.jpg`

## Описание (Steam BBCode)

```
[h1]Psi Zone — пси-зоны для DayZ[/h1]

Пси-поле, которое сводит с ума: шкала пси-воздействия, шок, фантомы, которых видишь только ты. Зоны создаются прямо в игре, без рестарта.

[h2]Как работает[/h2]
[list]
[*] круглые зоны с мягким краем: поле сильнее к центру
[*] шкала пси 0–100 %: растёт в зоне, спадает вне её; чем выше — тем больнее
[*] шок и «плывущий» экран, меньше выносливости
[*] на 95 % — унка: пси держит без сознания, пока игрок в зоне. Пси не убивает (настраивается)
[*] [b]фантомы[/b] — полупрозрачные мумии, их видит и слышит только игрок под пси-воздействием
[*] иконка мозга на экране: уровень, урон, защита
[/list]

[h2]Защита[/h2]
[list]
[*] [b]пси-шлем[/b] — пока цел, пси не копится
[*] [b]таблетки «Пси-блокада»[/b] — 60 секунд защиты, но тяжёлый шок
[*] другие шлемы и противогазы можно добавить с частичной защитой
[/list]

[h2]Для админа[/h2]
Команда [b]/psi[/b] (VPPAdminTools): [b]/psi add 150[/b] — зона вокруг себя, [b]/psi ahead 60 120[/b] — впереди, сила, таймер, рост, без фантомов, сохранение. Зона «вырастает» за секунды — удобно для сюжетных моментов. С модом [b]KPK[/b] — управление зонами в админском КПК.

[h2]Установка[/h2]
[list]
[*] сервер и клиенты: [b]-mod=@PsiZone[/b], ключ из папки Keys — в keys сервера
[*] требуется VPPAdminTools
[*] вместе с PSY_Emission не ставить (те же классы); старые types.xml и зоны PSY_Emission подхватываются
[/list]

Модель и текстуры пси-шлема и звук пси-фона — из мода PSY_Emission (автор разрешает модификацию). Скрипты написаны заново.

[hr][/hr]
[b]Psi Zone[/b] — psi fields with a psi level, shock, unconsciousness and phantoms only the affected player can see. Psi helmet and psi-block pills. Zones are created in game with /psi (VPPAdminTools). Server + client: -mod=@PsiZone. Requires VPPAdminTools. Helmet model, textures and ambient sound from PSY_Emission (modification allowed by its author).

Автор / Author: ZloyDed.dll
```
