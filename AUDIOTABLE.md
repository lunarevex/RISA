# RISA | AUDIO MMIO (0xFF9) GUIDE
I made this because having to mentally remember or randomly guessing for sound is exhausting.

## TABLE OF CONTENTS
- [How it works](#-how-it-works)
- [Note table](#musical-note-lookup-table)
  - [Examples](#examples)

## > HOW IT WORKS
> You write a 12-bit value into 0xFF9 (STOR), which sets a half-period in 44.1kHz samples between every square wave speaker flips. The math is:

$$\text{Frequency (Hz)} = \frac{44100}{2 \times \text{value}} = \frac{22050}{\text{value}}$$

Here are some ranges (I am not an audio person):
- 0: Silence / Mute
- 1–30: High pitch
- 30-150: Chiptune and musical notes (I think)
- 150-500: Deep audio (Bass)
- 500-4095: Too deep

## Musical Note Lookup Table
### > Since I am not an audio person, I asked an LLM to make a table for every note.


| Note | Bass (Octave 3) | Middle (Octave 4) | High (Octave 5) | Very High (Octave 6) |
| :--- | :--- | :--- | :--- | :--- |
| **C** | `169` (`130 Hz`) | `84` (`262 Hz`) | `42` (`525 Hz`) | `21` (`1050 Hz`) |
| **C# / Db** | `159` (`139 Hz`) | `80` (`276 Hz`) | `40` (`551 Hz`) | `20` (`1102 Hz`) |
| **D** | `150` (`147 Hz`) | `75` (`294 Hz`) | `38` (`580 Hz`) | `19` (`1161 Hz`) |
| **D# / Eb** | `142` (`155 Hz`) | `71` (`311 Hz`) | `35` (`630 Hz`) | `18` (`1225 Hz`) |
| **E** | `134` (`165 Hz`) | `67` (`329 Hz`) | `34` (`649 Hz`) | `17` (`1297 Hz`) |
| **F** | `126` (`175 Hz`) | `63` (`350 Hz`) | `32` (`689 Hz`) | `16` (`1378 Hz`) |
| **F# / Gb** | `119` (`185 Hz`) | `60` (`368 Hz`) | `30` (`735 Hz`) | `15` (`1470 Hz`) |
| **G** | `113` (`195 Hz`) | `56` (`394 Hz`) | `28` (`788 Hz`) | `14` (`1575 Hz`) |
| **G# / Ab** | `106` (`208 Hz`) | `53` (`416 Hz`) | `27` (`817 Hz`) | `13` (`1696 Hz`) |
| **A** | `100` (`220 Hz`) | `50` (`441 Hz`) | `25` (`882 Hz`) | `12` (`1838 Hz`) |
| **A# / Bb** | `94` (`235 Hz`) | `47` (`469 Hz`) | `24` (`919 Hz`) | `12` *(shares 12)* |
| **B** | `89` (`248 Hz`) | `45` (`490 Hz`) | `22` (`1002 Hz`) | `11` (`2005 Hz`) |


## RISA AUDIO MMIO | Examples
### > Coin Pickup (`B5` -> `E6`)
```r
MARK sfx_coin.
    WORD 22 6.
    WORD 17 18.
    WORD 0.
```