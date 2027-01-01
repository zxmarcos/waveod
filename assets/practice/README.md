# Practice loops

Real electric guitar, recorded straight from the pickups. The firmware does not carry them: they are kept for waveod
Studio to load, which it does not do yet.

Each file is a header, "WVLP", u8 1, u8 which, u16 0, u32 samples, u32 CRC-32 of the data, then IMA ADPCM (4 bits a
sample, `src/fw/sample_store.h`) at 17.64 kHz. A loop ends where it starts.

They come from **Guitar-TECHS: An Electric Guitar Dataset Covering Techniques, Musical Excerpts, Chords and Scales
Using a Diverse Array of Hardware**, by Hegel Pedroza, Termeh Taheri, Wallace Abreu, Ryan M. Corey and Iran R. Roman
(ICASSP 2025), <https://zenodo.org/records/14963133>, under the
[Creative Commons Attribution 4.0 International licence](https://creativecommons.org/licenses/by/4.0/). These files
stay under that licence. The authors do not endorse waveod.

| File | From | Changes |
|---|---|---|
| `lead.wvl` | `P3_music/audio/directinput/directinput_03.wav`, 5.45 s from 8.21 s | Cut to loop, its last 0.13 s faded out |
| `fingerstyle.wvl` | `P3_music/audio/directinput/directinput_01.wav`, 6.67 s from 9.90 s | Cut to loop |
| `chords.wvl` | `P1_singlenotes/audio/directinput/directinput_allsinglenotes.wav` | Eleven single notes arranged as a fingerpicked G, C, D, D at 112 BPM, equalized towards `fingerstyle.wvl` |

All three were also levelled, resampled to 17.64 kHz and compressed to 4 bits a sample.
