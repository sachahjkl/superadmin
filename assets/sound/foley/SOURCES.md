# Superadmin Foley

All sources: [CC0 1.0 Universal](https://creativecommons.org/publicdomain/zero/1.0/). Each link below opens the creator’s Freesound page. The source files were Freesound HQ MP3 previews.

Times are milliseconds from the decoded preview start. Ranges follow stem number order. The end time is exclusive.

| Ogg stem | Creator and recording | Source ranges (ms) |
| --- | --- | --- |
| shoe-1 to shoe-5 | [allrealsound, dress shoes on wood](https://freesound.org/people/allrealsound/sounds/161756/) | 3634–3950, 4852–5170, 6190–6520, 6712–6952, 7804–8110 |
| carpet-1 to carpet-4 | [sturmankin, light shoes on carpet](https://freesound.org/people/sturmankin/sounds/271929/) | 1920–2320, 3240–3640, 9955–10370, 23870–24280 |
| land | [BehanSean, jump landing](https://freesound.org/people/BehanSean/sounds/422419/) | 149–565 |
| cloth | [Nox_Sound, jacket movement](https://freesound.org/people/Nox_Sound/sounds/555307/) | 1920–2410 |
| punch-1 | [dansotak, punch into ground beef](https://freesound.org/people/dansotak/sounds/137705/) | 19234–19610 |
| punch-2 | [EugeneEverett, steak against wood](https://freesound.org/people/EugeneEverett/sounds/596483/) | 58–200 |
| punch-1 and punch-2, low layer | [Ultra-Edward, pillow punches](https://freesound.org/people/Ultra-Edward/sounds/792135/) | 509–766, 785–1008 |
| slap-1 | [peridactyloptrix, open palm on face](https://freesound.org/people/peridactyloptrix/sounds/209764/) | 205–336 |
| slap-2 | [magicjoshua, face slap](https://freesound.org/people/magicjoshua/sounds/704179/) | 110–325 |
| fall | [MelvinJaepel, body falling to ground](https://freesound.org/people/MelvinJaepel/sounds/435504/) | 2282–2750 |
| wood-1 and wood-3 | [p1llowt4lk, fist on wood table](https://freesound.org/people/p1llowt4lk/sounds/443289/) | 3791–4060, 11643–11940 |
| wood-2 | [Joao_Janz, wooden desk hit](https://freesound.org/people/Joao_Janz/sounds/485185/) | 84–402 |
| plastic-1 | [jomse, plastic canister on wood](https://freesound.org/people/jomse/sounds/525093/) | 0–394 |
| plastic-2 | [HenKonen, plastic container lid closing](https://freesound.org/people/HenKonen/sounds/757190/) | 31–525 |
| scrape | [deleted_user_2104797, chair scrape](https://freesound.org/people/deleted_user_2104797/sounds/325278/) | 20862–21470 |
| grasp | [Mediasaur, hand grabbing a key and keychain on plastic](https://freesound.org/people/Mediasaur/sounds/788053/) | 51–255 |

## Edits and checks

- High-pass filter: 58 Hz for shoes, 65 Hz for carpet, 90 Hz for cloth and 35 Hz elsewhere. Mono at 48 kHz.
- Squared sine fades (in/out, ms): 5/25 by default, shoes 5/65, carpet 12/95, cloth 30/75, plastic-1 2/30, scrape 10/40, pillow layers 6/36.
- Both punch layers start together. The pillow peaks at 62% and 54% of the respective strike peaks before final gain. All clips retain their recorded speed.
- FFmpeg libvorbis quality 5, encoder tag only. SoX decoded peaks: −3.22 to −2.85 dBFS. Each clip reaches −30 dBFS within 25 ms.
- The shoe creator reports faint traffic in the source. Selection used recording notes and waveform measurements. No listening test was available.
