# Integration contract

Today Hub opens a video project by .mlt path or Studio Home with no argument.
Pattimage accepts a .pattimage or image path and --preset with an image preset name.
File → Open Patti Hub launches the Hub again. Switching does not close any project.
## Local image exchange (ECO-002)

- Studio → File → Export → Send Timeline Frame to Pattimage takes a snapshot of
  the Program timeline and queues a one-frame PNG render at project resolution.
  Tagged proxies require a reachable original. The export does not change preview
  scale or save the timeline. If the sibling editor is absent, the frame is still
  available in Shared Images. The Pattimage working limit is 32 MP.
- Patti Hub → Shared Images shows up to 60 recent matching images per category.
  Search by project name or date. Open at full size or use a 1280 × 720 thumbnail
  document. The latter passes `--thumbnail-from <path>` to Pattimage and centers
  an editable layer scaled to cover the canvas.
- Pattimage → File → Add Shared Image as Layer fits the selected image within
  the existing canvas. Undo removes the layer. Both workflows keep the source
  pixels. File → Send Artwork to Studio writes a new flattened RGBA PNG while
  the editable document stays open. Save the layered .pattimage separately.
- Studio → File → Import Pattimage Artwork adds chosen PNGs to Media through
  the existing file import path. Placement on the timeline is manual.

Frames and Artwork live under `%LOCALAPPDATA%/PattiCreative/Exchange`.
Files have unique names and are retained across upgrades. Keep imported artwork
with the project media when moving a project. Deleting a referenced PNG can
break its video project. There is no background cleanup or synchronization.

Run `python tests/ecosystem/test_frame_exchange.py --melt <melt.exe>` in the
creative Python environment to check frame boundaries and lossless exports.
