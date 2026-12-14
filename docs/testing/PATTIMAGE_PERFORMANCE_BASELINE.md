# Local CPU measurements

Windows, Python 3.12.14 and the versions in apps/requirements.txt. A full
solid background, small 200×150 synthetic sprites and two styled titles.
Times in milliseconds for the first render and medians of five warm composites
and five expand/contract pairs. History swaps were below the 0.01 ms timer
display precision. The benchmark omits widget repaint, file I/O and user input.

| Canvas | Layers | Cold | Warm | Mask pair |
|---|---:|---:|---:|---:|
| 1280×720 | 10 | 29.56 | 7.74 | 3.85 |
| 1920×1080 | 20 | 28.16 | 18.79 | 5.60 |
| 3840×2160 | 30 | 68.89 | 67.57 | 22.97 |

The benchmark was run alongside unit tests. Large full-frame effects need
separate measurement. Profile thumbnail recreation, alpha scans and dirty
regions before introducing GPU work.
