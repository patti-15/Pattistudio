## What's new

- **Smoother preview when you open a project:** clips that had no proxy yet get one in the background, so seeking and fast forward / rewind no longer decode the full-size recording (a jump in a game recording took 0.3-0.5 s, with the proxy about 10 ms).
- **Play starts faster:** playback now starts after 3 prepared frames instead of 8 (on a slow PC the first frame came 0.2-0.6 s after pressing Play).

## Fixes
- Proxies are now made even when the hardware encoder does not work on the PC: the last retry uses the software encoder (before, no proxy was made and the preview stayed on the full-size video).
