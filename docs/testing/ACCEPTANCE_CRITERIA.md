# Alpha 0.1 Acceptance Criteria

Run on the owner's Windows PC with the portable build. Mark each: PASS / FAIL / NOT RUN, with notes.
Engine-level evidence (automated) is listed where it exists, but the manual result is what counts.

| # | Step | Result | Automated evidence |
|---|---|---|---|
| 1 | Launch the application | NOT RUN | CI launch smoke test |
| 2 | Create a new 1080p60 project | NOT RUN | |
| 3 | Import multiple video files | NOT RUN | |
| 4 | Import a music file | NOT RUN | |
| 5 | Import a transparent PNG | NOT RUN | engine: alpha composite |
| 6 | Place media on multiple tracks | NOT RUN | engine: 4 tracks |
| 7 | Play the composition | NOT RUN | |
| 8 | Seek to a specific frame | NOT RUN | |
| 9 | Trim a clip | NOT RUN | engine: in=30/out=329 |
| 10 | Split a clip | NOT RUN | |
| 11 | Move clips | NOT RUN | CI UI: drag clip above V1 creates V2 (SCREENSHOT5) |
| 12 | Delete clips | NOT RUN | |
| 13 | Ripple delete | NOT RUN | |
| 14 | Adjust video position and scale | NOT RUN | engine: affine keyframes |
| 15 | Adjust audio volume | NOT RUN | engine: volume −6 dB |
| 16 | Add text | NOT RUN | engine: dynamictext |
| 17 | Add a transition | NOT RUN | engine: luma dissolve |
| 18 | Add a visual effect | NOT RUN | engine: blur |
| 19 | Create keyframes / basic animation | NOT RUN | engine: keyframed rect |
| 20 | Undo and redo | NOT RUN | CI UI: Ctrl+Z / Ctrl+Shift+Z on the new-track move (SCREENSHOT11) |
| 21 | Save the project | NOT RUN | CI UI: Ctrl+S, saved MLT has the new track |
| 22 | Close the application | NOT RUN | CI UI: process closed |
| 23 | Reopen the project | NOT RUN | CI UI: relaunch with the project (SCREENSHOT10) |
| 24 | Verify saved editing state | NOT RUN | CI UI: V2 with clipA after reopen (SCREENSHOT10) |
| 25 | Export 1080p60 MP4 | NOT RUN | engine: 1920×1080, 60/1, 570 frames |
| 26 | Play result outside the app | NOT RUN | |
| 27 | Verify A/V sync | NOT RUN | engine: duration delta 14 ms (Linux) |
| 28 | Confirm source media unchanged | NOT RUN | engine: MD5 before/after |

Final acceptance: edit a representative YouTube gaming video start to finish; the owner decides if it is sufficient.
