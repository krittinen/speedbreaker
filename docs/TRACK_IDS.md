# Track list and ids

The ids the direct-race launch (`NFSMW_SKIPFE_RACE`, `NFSMW_SKIPFE_TRACK`) takes,
extracted from the retail Xbox 360 game files (USA dump) with
[`scripts/extract_race_ids.py`](../scripts/extract_race_ids.py). Run the script
against a dump's `NFS` folder (the one holding `ZDIR.BIN`) to regenerate the tables
for any region: the PAL discs carry the same data, only the `ZZDATA*.BIN` sizes
differ and `ZDIR.BIN` gives the offsets.

## The two ids

- `NFSMW_SKIPFE_RACE` — a **race event id** (the `EventID` of a race in the game's
  `GRaceDatabase`), e.g. `3.1.1` (Omega & Industries, coastal circuit) or `16.2.1`
  (Riverfront & Marina, the D-Day finale). `QuickGame::HandleSkipFEOptions` looks
  it up (`GetRaceFromName`, `Attrib::StringHash32` of the id) and builds the startup
  race from the race's `gameplay` attribute collection. Ids ending in `.r` are the
  reverse direction of a route and have their own track name. Without an id the
  game loads the city in free roam.
- `NFSMW_SKIPFE_TRACK` — a **TrackInfo number** (`SkipFETrackNumber`, default
  `2000`). This is the map. Every race event runs in track `2000`, **Most Wanted
  World** (region `L2RA`), steered by the race's own start, finish and checkpoint
  markers. The TrackInfo table's other 17 rows are the engine's leftover speedway,
  dev and test maps, and their region data is not on the disc — only
  `TRACKS\L2RA.BUN`, `TRACKS\STREAML2RA.BUN` and `Tracks\StreamL2RA_Perm.bun`
  exist — so `2000` is the only TrackInfo number that loads.

```
set NFSMW_SKIPFE=1
set NFSMW_SKIPFE_RACE=14.2.3      :: Rockridge & Union (reverse sprint)
set NFSMW_SKIPFE_TRACK=2000       :: Most Wanted World (L2RA), the only map
```

## Races with a track name (175 of 255)

`Event id` is the value for `NFSMW_SKIPFE_RACE`. `Track name` is the game's own
localisation of the track (`TRACKNAME_<id>`, dots to underscores, e.g.
`TRACKNAME_14_2_3` = "Rockridge & Union"). `Route` is the race's `gameplayvault`:
the gameplay vault (`3_1_1_circuit`, `14_2_3_r_sprint`, ...) that holds the race's
checkpoints and markers. `Kind` comes from the route name; `(reverse)` routes are
the `.r` events (or a vault named `..._r_...`, which is why 8.3.2, 13.2.2 and
14.2.3 show `(reverse)` without `.r` in the id — the game ships them that way;
8.3.2's `gameplayvault` even points at the `13_3_1_r_lap_ko` vault). `Region` is
the game's `Region` attribute (`city`, `coastal`, `college`). `Laps` is `NumLaps`
and `Length` is `RaceLength` in metres, where the race collection sets them (many
leave them to the gameplay defaults).

| Event id | Track name | Route | Kind | Region | Laps | Length m |
|---|---|---|---|---|---|---|
| `1.1.1` | Hastings | `1_1_1_circuit` | circuit | city |  | 28774 |
| `1.1.2` | Clubhouse | `1_1_2_circuit` | circuit | - |  | 16664 |
| `1.2.1` | Hwy 2001 | `1_2_1_sprint` | sprint | city |  | 13696 |
| `1.2.2` | Diamond Park | `1_2_2_sprint` | sprint | coastal |  | 11903 |
| `1.2.3` | Clubhouse & Lennox | `1_2_3_sprint` | sprint | - |  | 16033 |
| `1.2.4` | Industrial & Bristol | `1_2_4_sprint` | sprint | coastal |  | 9107 |
| `1.3.1` | Smuggler's Wharf | `1_3_1_lapknockout` | lap knockout | coastal |  | 18671 |
| `1.4.1` | Route 55 & Chase | `1_4_1_tollbooth` | tollbooth | coastal |  | 25022 |
| `1.4.2` | Petersburg & Camdem | `1_4_2_tollbooth` | tollbooth | - |  | 32095 |
| `1.5.1` | Union Row & Seaside | `1_5_1_speedtraprace` | speedtrap | - |  | 7729 |
| `1.5.2` | Warrent | `1_5_2_speedtraprace` | speedtrap | city |  | 9668 |
| `1.5.3` | Ironhorse & Bristol | `1_5_3_speedtrap` | speedtrap | college |  | 11898 |
| `1.7.3` | Terrace & Riverside | `1_7_3_drag` | drag | city |  | 1499 |
| `2.1.1` | Campus Interchange | `2_1_1_circuit` | circuit | - | 2 | 22309 |
| `2.1.1.r` | Country Club | `2_1_1_r_circuit` | circuit (reverse) | college |  | 22290 |
| `2.2.1` | Seaside Interchange | `2_2_1_sprint` | sprint | city |  | 13470 |
| `2.2.1.r` | Bay Bridge & Seaside | `2_2_1_r_sprint` | sprint (reverse) | coastal |  | 13430 |
| `2.4.1` | Beacon & Petersburg | `2_4_1_tollbooth` | tollbooth | coastal |  | 14980 |
| `2.4.2` | Petersburg & Bond | `2_4_2_tollbooth` | tollbooth | - |  | 19164 |
| `2.4.3` | Bond & Beacon Bridge | `2_4_3_tollbooth` | tollbooth | city |  | 21229 |
| `2.4.3.r` | Marina & Lennox | `2_4_3_r_tollbooth` | tollbooth (reverse) | city |  | 17295 |
| `2.5.1` | Lennox & Camden | `2_5_1_speedtrap` | speedtrap | city |  | 9209 |
| `2.7.1` | Camden & Seaside | `2_7_1_drag` | drag | coastal |  | 2112 |
| `3.1.1` | Omega & Industries | `3_1_1_circuit` | circuit | coastal | 4 | 13666 |
| `3.1.1.r` | Oil Refinery | `3_1_1_r_circuit` | circuit (reverse) | coastal |  | 13596 |
| `3.1.2` | Camden Tunnel | `3_1_2_circuit` | circuit | coastal | 2 | 12702 |
| `3.1.2.r` | Bay Bridge | `3_1_2_r_circuit` | circuit (reverse) | coastal |  | 12611 |
| `3.2.1` | Seagate & Camden | `3_2_1_sprint` | sprint | coastal |  | 11220 |
| `3.2.1.r` | Camden & Dunwich | `3_2_1_r_sprint` | sprint (reverse) | coastal |  | 11571 |
| `3.2.2` | Seaside & Lennox | `3_2_2_sprint` | sprint | coastal |  | 8762 |
| `3.3.1` | Riverside | `3_3_1_lap_ko` | lap knockout | - | 3 | 28296 |
| `3.3.1.r` | Petersburg Crossing | `3_3_1_r_knockout` | knockout (reverse) | college |  | 28645 |
| `3.3.2.r` | Valley & Hwy 201 | `3_3_2_r_knockout` | knockout (reverse) | city |  | 16029 |
| `3.4.1` | Petersburg Projects | `3_4_1_tollbooth` | tollbooth | city |  | 15530 |
| `3.4.1.r` | Petersburg & Project | `3_4_1_r_tollbooth` | tollbooth (reverse) | college |  | 15853 |
| `3.5.1` | Heritage & Warrent | `3_5_1_speedtrap` | speedtrap | college |  | 14347 |
| `3.5.2` | Masterson & Route 55 | `3_5_2_speedtrap` | speedtrap | coastal |  | 11199 |
| `3.7.3` | Boardwalk & Bayshore | `3_7_3_drag` | drag | coastal |  | 2138 |
| `4.1.1` | Waterfront | `4_1_1_circuit` | circuit | coastal | 4 | 8551 |
| `4.2.1` | Forest Green | `4_2_1_sprint` | sprint | city |  | 11993 |
| `4.2.1.r` | Hwy 99 & Projects | `4_2_1_r_sprint_race` | sprint (reverse) | college |  | 12113 |
| `4.3.1` | Chancellor Way | `4_3_1_lapknockout` | lap knockout | - | 3 | 15231 |
| `4.3.1.r` | College Switchback | `4_3_1_r_knockout` | knockout (reverse) | college |  | 15369 |
| `4.4.1` | North Bay & Beacon | `4_4_1_tollbooth` | tollbooth | coastal | 1 | 12544 |
| `4.4.1.r` | Wharf & North Bay | `4_4_1_r_tollbooth` | tollbooth (reverse) | coastal |  | 11808 |
| `4.5.1` | Hwy 99 | `4_5_1_speedtrap` | speedtrap | city | 1 | 8075 |
| `4.5.1.r` | Petersburg & Hwy 201 | `4_5_1_r_speedtrap` | speedtrap (reverse) | college |  | 8094 |
| `4.5.2` | Dunwich & Hills | `4_5_2_speedtrap` | speedtrap | coastal | 1 | 7028 |
| `4.5.3` | Terminal & Financial | `4_5_3_speedtrap` | speedtrap | coastal | 1 | 12899 |
| `4.7.4` | Rosewood & Heritage | `4_7_4_drag` | drag | college |  | 2139 |
| `5.1.1` | Ironhorse | `5_1_1_circuit` | circuit | city | 2 | 13528 |
| `5.1.1.r` | East Park | `5_1_1_r_Circuit` | circuit (reverse) | city |  | 13623 |
| `5.2.1` | Lyons & State | `5_2_1_sprint` | sprint | city |  | 14207 |
| `5.2.1.r` | State & Warrent | `5_2_1_r_sprint` | sprint (reverse) | college |  | 14208 |
| `5.2.2` | Beach & Chancellor | `5_2_2_sprint` | sprint | coastal |  | 7891 |
| `5.2.3` | Camden & Fisher | `5_2_3_sprint` | sprint | college |  | 8035 |
| `5.3.1` | Dunwich Village | `5_3_1_lap_ko` | lap knockout | coastal |  | 16676 |
| `5.4.1` | Stadium & Beacon | `5_4_1_tollbooth` | tollbooth | city |  | 13069 |
| `5.4.1.r` | Beacon & Riverfront | `5_4_1_r_tollbooth` | tollbooth (reverse) | coastal |  | 12994 |
| `5.5.1` | Country Club | `5_5_1_speedtrap` | speedtrap | - |  | 10506 |
| `5.5.1.r` | Industrial & Green | `5_5_1_r_speedtrap` | speedtrap (reverse) | coastal |  | 11023 |
| `5.5.2` | Fairmont & Clubhouse | `5_5_2_speedtrap` | speedtrap | city |  | 9007 |
| `5.5.2.r` | Green & Fairmont | `5_5_2_r_speedtrap` | speedtrap (reverse) | college |  | 8662 |
| `5.5.3` | Bond & Riverside | `5_5_3_speedtrap` | speedtrap | city |  | 7281 |
| `5.5.4` | State & Petersburg | `5_5_4_speedtrap` | speedtrap | college |  | 14204 |
| `6.1.1` | Little Italy | `6_1_1_circuit` | circuit | city | 2 | 8091 |
| `6.2.1` | Hwy 201 & Lyons | `6_2_1_p2p` | p2p | - | 1 | 7312 |
| `6.2.2` | West Park & Lyons | `6_2_2_p2p` | p2p | city | 1 | 5171 |
| `6.2.3` | Bond & Country Club | `6_2_3_sprint` | sprint | city |  | 9121 |
| `6.3.1` | Coastal | `6_3_1_lap_ko` | lap knockout | coastal | 3 | 11650 |
| `6.3.1.r` | Industrial Front | `6_3_1_r_knockout` | knockout (reverse) | coastal |  | 11632 |
| `6.4.1` | Interchange & Tunnel | `6_4_1_tollbooth` | tollbooth | - | 1 | 13009 |
| `6.4.1.r` | Bay Bridge & Forest | `6_4_1_r_tollbooth` | tollbooth (reverse) | coastal |  | 12964 |
| `6.4.2` | Penitentiary | `6_4_2_tollbooth` | tollbooth | coastal | 1 | 12570 |
| `6.5.1` | Boardwalk | `6_5_1_speedtraprace` | speedtrap | - | 1 | 8170 |
| `6.5.2` | North Bay & College | `6_5_2_speedtraprace` | speedtrap | coastal | 1 | 9897 |
| `6.5.3` | Hwy 99 & Campus | `6_5_3_speedtrap` | speedtrap | college |  | 6243 |
| `7.1.1` | Heritage & Omega | `7_1_1_circuit` | circuit | coastal |  | 11357 |
| `7.2.1` | Interchange & Bond | `7_2_1_sprint` | sprint | - | 1 | 7965 |
| `7.2.1.r` | Bond & Forest Green | `7_2_1_r_sprint` | sprint (reverse) | city |  | 8402 |
| `7.2.2` | Diamond Valley | `7_2_2_p2p` | p2p | - | 1 | 9851 |
| `7.2.2.r` | Valley & State | `7_2_2_r_sprint` | sprint (reverse) | city |  | 9809 |
| `7.2.3` | Stadium & Chase | `7_2_3_p2p` | p2p | - | 1 | 10595 |
| `7.3.1` | Century | `7_3_1_lap_ko` | lap knockout | - | 3 | 16911 |
| `7.4.1` | Hwy 201 & Hwy 99 | `7_4_1_tollbooth` | tollbooth | city | 1 | 13512 |
| `7.4.1.r` | Hwy 201 & Forest | `7_4_1_r_tollbooth` | tollbooth (reverse) | college |  | 13512 |
| `7.4.2` | Beach & Skyview | `7_4_2_tollbooth` | tollbooth | coastal | 1 | 10236 |
| `7.4.2.r` | Skyview & Coast | `7_4_2_r_tollbooth` | tollbooth (reverse) | college |  | 10236 |
| `7.4.3` | Route 55 & Projects | `7_4_3_tollbooth` | tollbooth | coastal | 1 | 9936 |
| `7.4.3.r` | Industrial & Omega | `7_4_3_r_tollbooth` | tollbooth (reverse) | city |  | 11895 |
| `7.5.1` | Fisher & Interchange | `7_5_1_speedtrap` | speedtrap | coastal | 1 | 8152 |
| `7.7.1.r` | Riverside & Terrace | `7_7_1_r_drag` | drag (reverse) | city |  | 1223 |
| `7.7.4` | Ocean & Harbor | `7_7_4_drag` | drag | coastal |  | 1685 |
| `8.2.1` | Camden & Ironwood | `8_2_1_sprint` | sprint | coastal | 1 | 12386 |
| `8.2.1.r` | Union Row & Ocean | `8_2_1_r_sprint` | sprint (reverse) | college |  | 12366 |
| `8.2.2` | Heritage & Diamond | `8_2_2_sprint` | sprint | college |  | 10100 |
| `8.3.1` | Cascade | `8_3_1_lap_ko` | lap knockout | city | 3 | 11431 |
| `8.3.2` | Hwy 201 | `13_3_1_r_lap_ko` | lap knockout (reverse) | college |  | 15005 |
| `8.5.1` | Dunwich & Bayshore | `8_5_1_speedtrap` | speedtrap | coastal |  | 6123 |
| `8.5.2` | Rose & Rockridge | `8_5_2_speedtrap` | speedtrap | college |  | 9715 |
| `8.7.5` | Union & Rockridge | `8_7_5_drag` | drag | college |  | 1854 |
| `9.1.1` | Dunwich Bay | `9_1_1_circuit` | circuit | coastal | 2 | 11856 |
| `9.1.1.r` | Gray Point | `9_1_1_r_circuit` | circuit (reverse) | coastal |  | 11371 |
| `9.2.1` | Camden & Route 55 | `9_2_1_sprint` | sprint | coastal | 1 | 12979 |
| `9.2.2.r` | Ironhorse & Coast | `9_2_2_r_sprint` | sprint (reverse) | college |  | 9509 |
| `9.3.1` | Fisher Road | `9_3_1_lapknockout` | lap knockout | coastal |  | 14941 |
| `9.4.1` | Skyview & Waterfront | `9_4_1_tollbooth` | tollbooth | - | 1 | 13146 |
| `9.4.1.r` | Waterfront & Hwy 99 | `9_4_1_r_tollbooth` | tollbooth (reverse) | coastal |  | 13146 |
| `9.4.2` | Bristol & Route 55 | `9_4_2_tollbooth` | tollbooth | coastal |  | 11871 |
| `9.5.1` | Seagate & Horn | `9_5_1_speedtrap` | speedtrap | - | 1 | 7858 |
| `9.5.2` | Hollis & Chancellor | `9_5_2_speedtrap` | speedtrap | - |  | 10090 |
| `9.5.3` | North Bay Cannery | `9_5_3_speedtrap_race` | speedtrap | coastal |  | 5946 |
| `9.7.1` | Seaside & Camden | `9_7_1_drag` | drag | coastal | 1 | 1286 |
| `10.2.1` | North Bay & Harbor | `10_2_1_sprint` | sprint | coastal | 1 | 7487 |
| `10.2.2` | Stadium & Hwy 1 | `10_2_2_sprint` | sprint | college |  | 10365 |
| `10.3.1` | Ocean Hills | `10_3_1_knockout` | knockout | coastal |  | 20813 |
| `10.3.2` | Bayshore | `10_3_2_knockout` | knockout | coastal | 3 | 15419 |
| `10.4.1` | Waterfront & Bristol | `10_4_1_tollbooth` | tollbooth | coastal | 1 | 9819 |
| `10.4.2` | Hwy 99 & Union | `10_4_2_tollbooth` | tollbooth | - | 1 | 9333 |
| `10.4.2.r` | Union & Hwy 99 | `10_4_2_r_tollbooth` | tollbooth (reverse) | college |  | 9325 |
| `10.7.3` | Harbor & Ocean | `10_7_3_drag` | drag | coastal |  | 1572 |
| `11.1.1` | Hillcrest Boundary | `11_1_1_circuit` | circuit | - | 2 | 14874 |
| `11.1.2` | Circle Rose | `11_1_2_circuit` | circuit | - | 2 | 10938 |
| `11.1.2.r` | Hospital Switchback | `11_1_2_r_circuit` | circuit (reverse) | college |  | 11309 |
| `11.2.1` | Beacon & Station | `11_2_1_sprint` | sprint | coastal | 1 | 5532 |
| `11.2.1.r` | Boundary & Marina | `11_2_1_r_sprint` | sprint (reverse) | college |  | 5227 |
| `11.4.1` | Route 55 & North Bay | `11_4_1_tollbooth` | tollbooth | coastal |  | 8819 |
| `11.4.2` | Chase & Waterfront | `11_4_2_tollbooth` | tollbooth | coastal | 1 | 10722 |
| `11.5.1` | Seaside & Fisher | `11_5_1_speedtrap_race` | speedtrap | coastal | 1 | 4303 |
| `11.5.1.r` | North Bay & Seaside | `11_5_1_r_speedtrap` | speedtrap (reverse) | coastal |  | 4281 |
| `11.5.2` | Rosewood & Hwy 99 | `11_5_2_speedtrap` | speedtrap | college |  | 6223 |
| `11.7.1` | Heritage & Rosewood | `11_7_1_drag` | drag | college |  | 2733 |
| `12.1.1` | Omega | `12_1_1_circuit` | circuit | - | 2 | 10413 |
| `12.1.1.r` | Boundary | `12_1_1_r_circuit` | circuit (reverse) | college |  | 10395 |
| `12.1.2` | Diamond | `12_1_2_circuit` | circuit | - | 2 | 14270 |
| `12.1.2.r` | Switchback | `12_1_2_r_circuit` | circuit (reverse) | college |  | 14256 |
| `12.2.1` | Chase & Bristol | `12_2_1_sprint` | sprint | coastal | 1 | 6125 |
| `12.2.1.r` | Bristol & Bayshore | `12_2_1_r_sprint` | sprint (reverse) | coastal |  | 6120 |
| `12.4.1` | Hwy 99 & Route 55 | `12_4_1_tollbooth` | tollbooth | - | 1 | 7722 |
| `12.4.2` | North Bay & Chase | `12_4_2_tollbooth` | tollbooth | coastal | 1 | 7611 |
| `12.5.1` | Hwy 4 & Clubhouse | `12_5_1_speedtrap` | speedtrap | college |  | 5809 |
| `12.7.3` | Bayshore & Boardwalk | `12_7_3_drag` | drag | coastal | 1 | 1406 |
| `13.2.1` | Rosewood & Lyons | `13_2_1_sprint` | sprint | college | 1 | 5898 |
| `13.2.2` | Campus & Chancellor | `13_2_2_r_Sprint` | sprint (reverse) | college |  | 6823 |
| `13.2.3` | Union & Hollis | `13_2_3_sprint` | sprint | college |  | 8957 |
| `13.3.1` | City Center | `13_3_1_lap_ko` | lap knockout | college | 3 | 7651 |
| `13.3.2` | Rosewood Drive | `13_3_2_lap_ko` | lap knockout | college | 3 | 16437 |
| `13.4.1` | Hwy 99 & Highlands | `13_4_1_tollbooth` | tollbooth | college | 1 | 8174 |
| `13.4.2` | Hwy 4 & Forest Green | `13_4_2_tollbooth` | tollbooth | college | 1 | 10095 |
| `13.5.1` | Diamond & State | `13_5_1_speedtrap` | speedtrap | - | 1 | 5371 |
| `13.5.2` | Forest & Ironwood | `13_5_2_speedtrap` | speedtrap | - | 1 | 6253 |
| `14.1.1` | Petersburg | `14_1_1_circuit` | circuit | college | 3 | 9094 |
| `14.1.2` | Heritage Heights | `14_1_2_cellphone_circuit` | circuit | college | 2 | 12012 |
| `14.2.1` | Hwy 99 & State | `14_2_1_sprint` | sprint | college |  | 8003 |
| `14.2.2` | Clubhouse & Hollis | `14_2_2_sprint` | sprint | college |  | 5961 |
| `14.2.2.r` | Heritage & Campus | `14_2_2_r_sprint` | sprint (reverse) | college |  | 5767 |
| `14.2.3` | Rockridge & Union | `14_2_3_r_sprint` | sprint (reverse) | college |  | 8265 |
| `14.2.4` | Stadium & Hwy 99 | `14_2_4_sprint` | sprint | college |  | 7809 |
| `14.3.1` | Rosewood College | `14_3_1_lapknockout` | lap knockout | college |  | 11878 |
| `14.3.1.r` | Rosewood Hillcrest | `14_3_1_r_lap_ko` | lap knockout (reverse) | college |  | 11646 |
| `14.4.1` | Skyview & Campus | `14_4_1_tollbooth` | tollbooth | - |  | 8200 |
| `15.1.1` | Ironwood Estates | `15_1_1_circuit` | circuit | college | 2 | 6822 |
| `15.1.1.r` | Highlands | `15_1_1_circuit_reversed` | circuit (reverse) | college | 2 | 6867 |
| `15.1.2` | Campus Way | `15_1_2_circuit` | circuit | college | 2 | 9071 |
| `15.2.1` | Diamond & Union | `15_2_1_sprint` | sprint | college | 1 | 5555 |
| `15.2.1.r` | Rosewood & State | `15_2_1_sprint_reverse` | sprint (reverse) | college |  | 6586 |
| `15.3.1` | Hickley Field | `15_3_1_knockout` | knockout | college |  | 8072 |
| `16.1.1` | Warrent Road | `16_1_1_circuit` | circuit | city | 2 |  |
| `16.1.1.r` | Century Square | `16_1_1_r_circuit` | circuit (reverse) | city |  | 6624 |
| `16.2.1` | Riverfront & Marina | `16_2_1_d_day_intro` | d_day_intro | city | 1 |  |
| `16.2.2` | Financial & Shipyard | `16_2_2_sprint` | sprint | city | 1 |  |
| `16.2.3` | Waterfront & Century | `16_2_3_sprint` | sprint | city | 1 |  |
| `21.1.1` | City Perimeter | `21_1_1_circuit` | circuit | city |  | 15920 |
| `21.2.1` | Seaside & Power Station | `21_2_1_sprint` | sprint | coastal |  | 6067 |
| `21.2.2` | NFS World Loop | `21_2_2_sprint` | sprint | - |  | 27163 |

## Other race events (80)

These have an `EventID` too, so `NFSMW_SKIPFE_RACE` resolves them, but the
localisation has no `TRACKNAME_` string for them: the Challenge Series (19.8.x,
70 events), the two D-Day specials (16.1.0 partial D-Day, 16.8.1 NIS), the epic
pursuit (1.8.1), the test events (20.x, 99.1.1, `MaxLoad`).

| Event id | Route | Kind | Region | Laps | Length m |
|---|---|---|---|---|---|
| `1.8.1` | `epic_pursuit` | epic_pursuit | city |  |  |
| `16.1.0` | `16_1_0_partial_dday` | partial_dday | - | 1 |  |
| `16.8.1` | `-` | - | - |  |  |
| `19.8.1` | `challenge_01_pursuit_length` | challenge_01_pursuit_length | college |  |  |
| `19.8.2` | `challenge_02_cops_destroyed` | challenge_02_cops_destroyed | college |  |  |
| `19.8.3` | `challenge_03_pursuit_evasion_time` | challenge_03_pursuit_evasion_time | college |  |  |
| `19.8.4` | `challenge_04_cost_to_state` | challenge_04_cost_to_state | college |  |  |
| `19.8.5` | `challenge_05_roadblocks_dodged` | challenge_05_roadblocks_dodged | college |  |  |
| `19.8.6` | `challenge_06_cops_hit` | challenge_06_cops_hit | coastal |  |  |
| `19.8.7` | `challenge_07_infractions` | challenge_07_infractions | coastal |  |  |
| `19.8.8` | `challenge_08_spike_strips_dodged` | challenge_08_spike_strips_dodged | coastal |  |  |
| `19.8.9` | `challenge_09_pursuit_evasion_time` | challenge_09_pursuit_evasion_time | coastal |  |  |
| `19.8.10` | `challenge_10_pursuit_length` | challenge_10_pursuit_length | coastal |  |  |
| `19.8.11` | `challenge_11_roadblocks_dodged` | challenge_11_roadblocks_dodged | coastal |  |  |
| `19.8.12` | `challenge_12_infractions` | challenge_12_infractions | coastal |  |  |
| `19.8.13` | `challenge_13_cops_hit` | challenge_13_cops_hit | coastal |  |  |
| `19.8.14` | `challenge_14_cost_to_state` | challenge_14_cost_to_state | coastal |  |  |
| `19.8.15` | `challenge_15_cops_destroyed` | challenge_15_cops_destroyed | coastal |  |  |
| `19.8.16` | `challenge_16_pursuit_evasion_time` | challenge_16_pursuit_evasion_time | city |  |  |
| `19.8.17` | `challenge_17_roadblocks_dodged` | challenge_17_roadblocks_dodged | city |  |  |
| `19.8.18` | `challenge_18_cops_hit` | challenge_18_cops_hit | city |  |  |
| `19.8.19` | `challenge_19_infractions` | challenge_19_infractions | city |  |  |
| `19.8.20` | `challenge_20_pursuit_length` | challenge_20_pursuit_length | city |  |  |
| `19.8.21` | `challenge_21_roadblocks_dodged` | challenge_21_roadblocks_dodged | city |  |  |
| `19.8.22` | `challenge_22_cops_destroyed` | challenge_22_cops_destroyed | city |  |  |
| `19.8.23` | `challenge_23_cost_to_state` | challenge_23_cost_to_state | city |  |  |
| `19.8.24` | `challenge_24_pursuit_evasion_time` | challenge_24_pursuit_evasion_time | city |  |  |
| `19.8.25` | `challenge_25_cops_destroyed` | challenge_25_cops_destroyed | city |  |  |
| `19.8.26` | `challenge_26_pursuit_evasion_time` | challenge_26_pursuit_evasion_time | city |  |  |
| `19.8.27` | `challenge_27_cost_to_state` | challenge_27_cost_to_state | city |  |  |
| `19.8.28` | `challenge_28_cops_destroyed` | challenge_28_cops_destroyed | city |  |  |
| `19.8.29` | `challenge_29_roadblocks_dodged` | challenge_29_roadblocks_dodged | city |  |  |
| `19.8.30` | `challenge_30_pursuit_length` | challenge_30_pursuit_length | city |  |  |
| `19.8.31` | `challenge_burgerking` | challenge_burgerking | - |  |  |
| `19.8.32` | `challenge_tollbooth_01` | challenge_tollbooth_01 | college |  |  |
| `19.8.33` | `challenge_tollbooth_02` | challenge_tollbooth_02 | college |  |  |
| `19.8.34` | `challenge_tollbooth_03` | challenge_tollbooth_03 | college |  |  |
| `19.8.35` | `challenge_tollbooth_04` | challenge_tollbooth_04 | college |  |  |
| `19.8.36` | `challenge_tollbooth_05` | challenge_tollbooth_05 | coastal |  |  |
| `19.8.37` | `challenge_tollbooth_06` | challenge_tollbooth_06 | coastal |  |  |
| `19.8.38` | `challenge_tollbooth_07` | challenge_tollbooth_07 | coastal |  |  |
| `19.8.39` | `challenge_tollbooth_08` | challenge_tollbooth_08 | coastal |  |  |
| `19.8.40` | `challenge_tollbooth_09` | challenge_tollbooth_09 | college |  |  |
| `19.8.41` | `challenge_tollbooth_10` | challenge_tollbooth_10 | coastal |  |  |
| `19.8.42` | `challenge_tollbooth_11` | challenge_tollbooth_11 | college |  |  |
| `19.8.43` | `challenge_tollbooth_12` | challenge_tollbooth_12 | college |  |  |
| `19.8.44` | `challenge_tollbooth_13` | challenge_tollbooth_13 | coastal |  |  |
| `19.8.45` | `challenge_tollbooth_14` | challenge_tollbooth_14 | city |  |  |
| `19.8.46` | `challenge_tollbooth_15` | challenge_tollbooth_15 | coastal |  |  |
| `19.8.47` | `challenge_tollbooth_16` | challenge_tollbooth_16 | coastal |  |  |
| `19.8.48` | `challenge_tollbooth_17` | challenge_tollbooth_17 | college |  |  |
| `19.8.49` | `challenge_tollbooth_18` | challenge_tollbooth_18 | coastal |  |  |
| `19.8.50` | `challenge_tollbooth_19` | challenge_tollbooth_19 | college |  |  |
| `19.8.51` | `challenge_tollbooth_20` | challenge_tollbooth_20 | college |  |  |
| `19.8.52` | `challenge_tollbooth_21` | challenge_tollbooth_21 | city |  |  |
| `19.8.53` | `challenge_tollbooth_22` | challenge_tollbooth_22 | coastal |  |  |
| `19.8.54` | `challenge_tollbooth_23` | challenge_tollbooth_23 | coastal |  |  |
| `19.8.55` | `Challenge_tollbooth_24` | challenge_tollbooth_24 | city |  |  |
| `19.8.56` | `challenge_tollbooth_25` | challenge_tollbooth_25 | coastal |  |  |
| `19.8.57` | `challenge_tollbooth_26` | challenge_tollbooth_26 | city |  |  |
| `19.8.58` | `challenge_tollbooth_27` | challenge_tollbooth_27 | college |  |  |
| `19.8.59` | `challenge_tollbooth_28` | challenge_tollbooth_28 | coastal |  |  |
| `19.8.60` | `challenge_tollbooth_29` | challenge_tollbooth_29 | coastal |  |  |
| `19.8.61` | `challenge_tollbooth_30` | challenge_tollbooth_30 | college |  |  |
| `19.8.62` | `challenge_tollbooth_31` | challenge_tollbooth_31 | city |  |  |
| `19.8.63` | `challenge_tollbooth_32` | challenge_tollbooth_32 | coastal |  |  |
| `19.8.64` | `challenge_tollbooth_33` | challenge_tollbooth_33 | city |  |  |
| `19.8.65` | `challenge_tollbooth_34` | challenge_tollbooth_34 | college |  |  |
| `19.8.66` | `challenge_31_spike_strips_dodged` | challenge_31_spike_strips_dodged | city |  |  |
| `19.8.67` | `challenge_32_cops_hit` | challenge_32_cops_hit | city |  |  |
| `19.8.68` | `challenge_33_cost_to_state` | challenge_33_cost_to_state | city |  |  |
| `19.8.69` | `challenge_34_pursuit_length` | challenge_34_pursuit_length | city |  |  |
| `19.9.70` | `challenge_35_collectors_edition` | challenge_35_collectors_edition | city |  |  |
| `20.1.1` | `20_1_1_circuit_test` | circuit | - |  |  |
| `20.2.1` | `20_2_1_rival_race` | rival_race | - | 1 |  |
| `20.2.2` | `-` | - | - |  |  |
| `20.5.1` | `20_5_1_speedtraps` | speedtrap | - |  |  |
| `20.8.1` | `20_8_1_escape_the_cops` | escape_the_cops | - | 1 |  |
| `99.1.1` | `-` | - | - | 2 |  |
| `MaxLoad` | `20_1_2_maxcarload` | maxcarload | - | 10 |  |

## TrackInfo table (`NFSMW_SKIPFE_TRACK`)

`GLOBAL\GLOBALB.BUN`, bChunk `0x00034201` (18 entries of `0x120` bytes; little-endian
fields, the game's loader byte-swaps them). `Usage` is the `UsageFlags` bit set:
1 circuit, 2 drag, 4 sprint, 8 drift, 16 free run, 32 tournament, 64 lap knockout,
128 smokeshow, 256 cash knockout, 512 party, 1024 carshow, 2048 short track,
4096 street cross, 8192 racing league. `Length` is `TrackLength`; the two times are
the table's `TimeToBeatForwards_ms` / `TimeToBeatReverse_ms` values.

| TrackNumber | Name | Track directory | Region | Usage | P2P | Length | Time fwd | Time rev |
|---|---|---|---|---|---|---|---|---|
| `2000` | Most Wanted World | `Location2\Track_2000` | L2RA | circuit, free run, tournament, lap knockout | 0 | 0 | 71600 | 78380 |
| `2200` | CG Visual Target | `Location2\Track_2001` | L2RB | - | 0 | 0 | 71600 | 78380 |
| `2400` | XBox2 Test | `Location2\Track_2003` | L2RD | - | 0 | 0 | 71600 | 78380 |
| `2401` | PS2 Comparison | `Location2\Track_2004` | L2RE | - | 0 | 0 | 71600 | 78380 |
| `2700` | 27XX - Speedway Racing | `Location2\Track_2700` | L2RG | circuit, free run, tournament, lap knockout | 0 | 0 | 71600 | 78380 |
| `2701` | 2701 - Speedway Industrial #1 | `Location2\Track_2701` | L2RG | - | 0 | 1634 | 71600 | 78380 |
| `2702` | 2702 - Speedway Industrial #2 | `Location2\Track_2702` | L2RG | - | 0 | 2297 | 71600 | 78380 |
| `2703` | 2703 - Speedway Industrial #3 | `Location2\Track_2703` | L2RG | - | 0 | 3115 | 71600 | 78380 |
| `2704` | 2704 - Speedway Industrial #4 | `Location2\Track_2704` | L2RG | - | 0 | 3811 | 71600 | 78380 |
| `2705` | 2705 - Speedway Industrial #5 | `Location2\Track_2705` | L2RG | - | 0 | 0 | 71600 | 78380 |
| `2706` | 2706 - Speedway Dyno Testing | `Location2\Track_2706` | L2RG | - | 0 | 0 | 71600 | 78380 |
| `2707` | 2707 - SW Circuit/URL Tune | `Location2\Track_2707` | L2RG | - | 0 | 0 | 71600 | 78380 |
| `2708` | 2708 - SW Drift/StreetX Tune | `Location2\Track_2708` | L2RG | - | 0 | 0 | 71600 | 78380 |
| `2709` | 2709 - SW Drag Tune | `Location2\Track_2709` | L2RG | - | 1 | 1083 | 71600 | 78380 |
| `2801` | FX Testing | `Location4\Track_2801` | L2RY | circuit, free run, tournament, lap knockout | 0 | 0 | 71600 | 78380 |
| `2901` | (2901) Whitey's World | `Location4\Track_2901` | L2RZ | - | 0 | 0 | 71600 | 78380 |
| `2902` | 2902 - Xenon Snapshot | `Location2\Track_2902` | L2RX | - | 0 | 0 | 71600 | 78380 |
| `5400` | (5400) Carbon | `Location5\Track_2003` | L5RD | - | 0 | 0 | 71600 | 78380 |

Only `2000` (Most Wanted World) has a region (L2RA) whose data is in the archive.
The rest are left over from other maps: the Speedway blocks (2700-2709, region
L2RG), `(5400) Carbon` (L5RD), `FX Testing` (L2RY), `(2901) Whitey's World` (L2RZ),
`2902 - Xenon Snapshot` (L2RX) and the platform/engine test maps (2200-2401, L2RB-L2RE).

## Localised track names with no race event (34)

`LANGUAGES\ENGLISH.BIN` has `TRACKNAME_` strings for these ids, but the gameplay
data has no race collection with that `EventID` (mostly drag events cut from the
shipped career):

| Event id | Localised name |
|---|---|
| `1.7.1` | Hollis Boulevard |
| `1.7.1.r` | State Street |
| `1.7.2` | Riverfront & Valley |
| `2.7.3` | Row & Rockridge |
| `2.7.3.r` | Rockridge & Ironwood |
| `3.3.2` | Valley Interchange |
| `3.7.1` | Warrent & Hwy 201 |
| `3.7.2` | Forest & Highlands |
| `4.2.2` | Ocean Hills & Beacon |
| `4.7.1` | Industrial & Hwy 201 |
| `4.7.2` | Hickley & State |
| `4.7.3` | Asylum & Route 55 |
| `5.7.1` | Seagate & Omega |
| `5.7.2` | Coast & Beacon Point |
| `5.7.3` | North Bay & Fisher |
| `5.7.4` | Projects & Stadium |
| `7.7.3` | Projects & Warrent |
| `7.7.3.r` | Hwy 201 & Seaside |
| `8.7.1` | Riverfront & Hwy 201 |
| `8.7.1.r` | Riverfront Stadium |
| `8.7.2` | Petersburg & Hwy 1 |
| `8.7.3` | Stadium & Projects |
| `8.7.3.r` | Hwy 201 |
| `9.2.2` | Boardwalk & Boundary |
| `9.7.1.r` | Cannery & Bristol |
| `10.7.1` | Heritage & Boardwalk |
| `10.7.1.r` | Boardwalk & Heritage |
| `10.7.2` | Dunwich & Coast |
| `10.7.2.r` | Coast & Dunwich |
| `12.7.1` | Route 55 & Camden |
| `12.7.2` | Chase & Clubhouse |
| `12.7.3.r` | Rosewood Circle |
| `13.2.2.r` | Chancellor & Campus |
| `13.3.1.r` | Stadium |

## Where the numbers come from

- `NFS\ZDIR.BIN` lists the 1390 files in the `ZZDATA0..9.BIN` big files: 24-byte
  little-endian records `{u32 nameHash, int32 fileNumber, int32 localSector,
  int32 totalSector, int32 size, u32 checksum}`; the name hash is the game's
  `bFileGetFilenameHash` (`h = h * 33 + upper(c)`, `'/' -> '\'`, from 0xFFFFFFFF)
  and the data is at `localSector * 2048` in `ZZDATA<fileNumber>.BIN`.
- **TrackInfo**: `TrackInfo::LoaderTrackInfo` (360: `sub_824B9160`, registered for
  chunk `0x00034201` in the chunk-loader table at `0x8290B1A0`) reads the bChunk
  `{u32 id, u32 size}` and `NumTrackInfo = size / 0x120`, then swaps every field in
  place (`lwbrx`), so the payload is little-endian. Field offsets are those of
  `TrackInfo.hpp` in the GameCube reference decompilation.
- **Races**: `GLOBAL\GAMEPLAY.BIN` is an AttribSys VPAK (`AttribVaultPackHeader`,
  272 vaults: `3_1_1_circuit`, `race_bin_01`..`race_bin_15`, `gpcore`,
  `race_bin_challenge`, ...). Each vault's `.vlt` is a chain of big-endian chunks
  (`DepN`, `StrN`, `DatN`, `ExpN`, `PtrN`); `ExpN` points at `gameplay` class
  collections (`CollectionLoadData` + `AttribEntry` array, `AttribCollection.cpp`),
  whose pointer values are fixed up by `PtrN` (type 3, index 1) into the vault's
  `.bin` (`StrE`) blob. 255 collections carry an `EventID`; they are the races.
  Attribute keys are the `Hash::gameplay` constants of the reference `gameplay.h`
  (`EventID` 0xA78403EC, `Name` 0x3E225EC1, `gameplayvault` 0x93FD9FDA, `Region`
  0xCB01E454, `NumLaps` 0x0EBDC165, `RaceLength` 0x7C11C52E); the collection's
  parent is one of the gameplay template keys (`circuit` 0x2118EFDB, `p2p`
  0x164A86F5, `drag` 0x489DACC5, `tollboothrace` 0x63FAF9C3, `speedtraprace`
  0x8D217DC7, `lapknockout` 0x1B298A8B).
- **Track names**: `LANGUAGES\ENGLISH.BIN` is a `0x39000` chunk; its header
  (`LanguageChunkHeader` at +8) gives the `WideCharHistogram` (+0x10), 4520
  `{u32 hash, u32 stringOffset}` records (+0x1814) and the packed string table
  (+0xA554). `CalcLanguageHash("TRACKNAME_", race)` is
  `FEHashUpper("TRACKNAME_" + EventID with '.' -> '_')`; the string is
  `WideCharHistogram::UnpackString`-packed (bytes >= 0x80 index the histogram).
  175 of the 255 events resolve; the 80 that do not are listed above.

## Track maps

Every race also has a map image: the texture `TRACK_MAP_<event id>` in the streaming
texture pack `TRACKS\L2RA\TrackMaps.bin`. `uiTrackMapStreamer.cpp` hashes it with
`CalcLanguageHash("TRACK_MAP_", race)` = `FEHashUpper("TRACK_MAP_" + event id with '.' -> '_')`,
so `3.1.1` is `TRACK_MAP_3_1_1` and its reverse `3.1.1.r` is `TRACK_MAP_3_1_1_R`. The map is the
whole city in dark satellite style with that event's route drawn in white; the chequered tick is
the start/finish.

`docs/track_maps/<event id>.png` holds them all — 248 PNGs, 512x512 (halved from the native
1024x1024 with bilinear filtering), 53.1 MB — written by
[`scripts/extract_track_maps.py`](../scripts/extract_track_maps.py) (run it against a dump's
`NFS` folder to regenerate; needs numpy and Pillow). 248 of the 255 events have a map; the 7
without one are `16.8.1`, `20.1.1`, `20.2.2`, `20.5.1`, `20.8.1`, `99.1.1` and `MaxLoad`.

The pack has 297 entries; the other 49 are not a race event id: the plain world map
`TRACK_MAP` (no route), `TRACK_MAP_UNLOCK_1`, `TRACK_MAP_UNLOCK_2`, `TRACK_MAP_E3DEMO`,
`TRACK_MAP_OPM`, and cut routes whose ids have no race collection (`TRACK_MAP_1_7_1`,
`TRACK_MAP_7_7_3_R`, `TRACK_MAP_13_4_1_0`, ... — many are the unused `TRACKNAME` records listed
above). Each entry's `TextureInfo.DebugName` is its `TRACK_MAP_...` name.

How a map is stored: `TRACKS\L2RA\TrackMaps.bin` (ZDIR hash `0x0d83357d`, 54,585,216 bytes) is
a `0xB3300000` texture pack. Its `0xB3310000` info chunk holds the `0x33310001`
`TexturePackHeader` ("TRACKMAPS"), `0x33310002` name-hash keys and `0x33310003` 297
`eStreamingEntry` records of 24 bytes (`{u32 NameHash, u32 ChunkByteOffset, i32 ChunkByteSize,
i32 UncompressedSize, u8 UserFlags, u8 Flags, u16 RefCount, u32 ChunkData}`, offsets from the
start of the pack); `0xB3320000` (`0x33320003`) is the blob the entries point into. Each entry
is a JDLZ block (the decoder is `Jdlz()` in `runtime/gpu/texture_override.cpp`) unpacking to
524444 bytes: the 1024x1024 DXT1 (BC1) image, 524288 bytes, then its `TextureInfo` (`0x7C`
bytes at `0x80000`: `DebugName`, 1024x1024, `ImageCompressionType` 34 = `TEXCOMP_DXTC1`, 1 mip
level) and `0x20` more bytes. The image data is in Xenos tiled 2D layout with 8in16 endianness:
undo it with the renderer's untile formula `tiled2D(x, y, pitch, bppLog2)` (`pitch` 256 blocks,
`bppLog2` 3 — `runtime/gpu/renderer.cpp`) and `swapWord(word, 1)` on every 32-bit word, then a
plain BC1 decode. Read linearly the bytes are noise.

