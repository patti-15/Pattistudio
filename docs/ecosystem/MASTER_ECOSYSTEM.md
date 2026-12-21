# Patti Creative Ecosystem

Windows personal creative tools. English interface and documentation, Turkish owner communication.
The working video baseline is [v0.1.321](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.321).
Hub and Pattimage are a development preview on feature/eco-hub-pattimage.

## Local build

From the repository root with 64-bit Python 3.12 in a fresh virtual environment:

```powershell
python -m pip install -r apps/requirements.txt
python tests/ecosystem/test_editor.py
python tests/ecosystem/benchmark.py
python apps/PattiHub.py
python apps/package_preview.py dist
dist/PattiCreative/PattiHub.exe --self-test
dist/PattiCreative/Pattimage.exe --self-test
dist/PattiCreative/PattiConvertor.exe --self-test
```

Keep all three executables and _internal together. Studio is discovered separately.

### PattiConvertor

Open PattiConvertor in the Hub sidebar. Paste a single YouTube video or Shorts
link, choose Analyze, select an available MP4 resolution or MP3 bitrate, then
choose Download. MP4 uses the highest available frame rate at that resolution.
MP3 bitrate is the output encoding rate. Converting cannot restore lost audio detail.
Use only media you have permission to download. Live streams, account sign-in,
and playlist downloads are outside this workflow.

Queue pause takes effect after the active transfer. Cancel requests stop at
the next download or processing checkpoint. Double-click a completed item to
open it. History stores the last 50 successful results locally. Clearing history
keeps the files. Closing discards pending jobs after confirmation.

The Windows package includes yt-dlp, yt-dlp-ejs and Deno. FFmpeg and FFprobe
come from the adjacent Studio bin folder, the default Studio install or PATH.
Run tests/ecosystem/test_convertor.py offline. The optional PattiConvertor.exe
--test-online check downloads the Blender Foundation's Big Buck Bunny in two
formats to a temporary folder and checks both with FFprobe.
Run the frozen tests synchronously and check the exit codes. No background service.
The video build remains independent. See [architecture](ECOSYSTEM_ARCHITECTURE.md),
[Hub](../hub/HUB_DESIGN.md), [editor](../pattimage/MASTER_DESIGN.md),
[acceptance](../testing/PATTIMAGE_ACCEPTANCE_CRITERIA.md) and HANDOFF 8k.

Milestones follow dependencies. First open independent apps, then validate the complete
thumbnail flow, then extend practical tools and full-quality still exchange.
Only prepare a public package after regression, third-party notice and owner review.
