# Local services

apps/shared.py supplies program paths, detached launch, presets, settings and themes.
Hub.ini under LocalAppData/PattiCreative stores the selected product, executable override,
pinned/hidden project paths, recent paths and style recipes. It contains no credentials.
The video editor's recent.ini is read only. A frozen launcher clears its inherited DLL
directory during process creation to keep the video editor on its own Qt runtime.
