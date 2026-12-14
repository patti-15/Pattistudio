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
python -m PyInstaller --distpath dist --workpath build/creative apps/desktop.spec
dist/PattiCreative/PattiHub.exe --self-test
dist/PattiCreative/Pattimage.exe --self-test
```

Keep both executables and _internal together. Studio is discovered separately.
Run the frozen tests synchronously and check the exit codes. No background service.
The video build remains independent. See [architecture](ECOSYSTEM_ARCHITECTURE.md),
[Hub](../hub/HUB_DESIGN.md), [editor](../pattimage/MASTER_DESIGN.md),
[acceptance](../testing/PATTIMAGE_ACCEPTANCE_CRITERIA.md) and HANDOFF 8k.

Milestones follow dependencies. First open independent apps, then validate the complete
thumbnail flow, then extend practical tools and full-quality still exchange.
Only prepare a public package after regression, third-party notice and owner review.
