# Changelog

All notable changes to Patti’studio. Format: Keep a Changelog. Versions follow the roadmap (0.1 = Alpha).

## [Unreleased]

### Added
- Timeline > Edit > Apply Default Transition (Ctrl+D, also in the clip's right-click menu), as in Premiere: a one-second dissolve on the cut nearest the playhead on the current track. It uses unused media past the cut when there is some; otherwise the right clip slides over the left one. Select the transition to change its type in Properties; one Undo removes it.
- Fixed (owner report): a Stickers graphic, text or transition dropped on a video clip went into the video's own track as a separate clip. It now goes above the video as an overlay (the nearest free video track above, or a new one), and a sound goes to a free audio track.
- Effects can be dragged from the effect list (Effect Controls > +) onto a clip in the timeline; the effect is applied to that clip, as in Premiere.
- Properties for media clips: Speed and Media are folding sections like Transform (owner reference); Speed starts open, the media details (codec, resolution, tracks) start folded.
- Timeline (owner reference): audio clips are dark red with bright red waveforms, and the waveform under video clips is light, so sound is easy to see. The red timecode is no longer cut off.
- Top bar after the owner reference: workspace tabs in the middle (Editing, Color, Effects, Audio; they switch the existing layouts, the active one is underlined in red) and the Patti'studio mark left of the menus. The monitor's playhead timecode is red, larger and without a box.
- Design language (owner reference): the panel with keyboard focus shows a red line on its title; text boxes, number boxes, drop-downs and buttons are flat (dark fill, thin border, red when focused) instead of classic Windows controls; group boxes and table headers lose their frames.
- Properties panel: Transform (Position, Scale, Rotation) and Opacity on top for a video clip in the timeline, as in the owner's reference. Values in red can be typed; the first change adds the Size, Position & Rotate effect to the clip, so Effect Controls shows the same values, and every change is one undo step. Animated (keyframed) transforms are shown but edited in Effect Controls.
- New default layout after the owner's reference image (layout version 7, applied once): an icon rail on the left edge (Project, Effects, Stickers, Files, Export, History) brings that panel to the front; Project panels on the left, Properties and Effect Controls on the right, the Program monitor in the middle and the timeline across the whole bottom with the audio meter at its right.
- Properties panel for media clips is calmer (owner request): speed and duration on top, media info as a plain list without grid lines, the rarely used settings (aspect ratio, scan mode, color range, rotation, LUT) folded under Advanced, Comments folded under Notes (opens by itself when the clip has notes). Convert, Reverse and Reload moved into the Clip Actions menu; Proxy stays a button.
- Track kinds (TIMELINE-004): Timeline menu > Track Operations has Add Graphics Track, Add Effects Track and Track Kind (Video / Graphics / Effects) for the current video track. Each kind has a color strip on the track head: video dark red, graphics amber, effects pink-red, audio gray. The kind is saved in the project (`pattistudio:track_kind`) and can be undone.
- Timeline > Marker: Detect Scene Changes, Detect Silence and Detect Black Frames (TOOLS-002). FFmpeg checks the selected clip in the background and adds markers: a red marker at each scene change, a gray range marker over each silent part (below -35 dB for at least 0.5 s), a dark range marker over each black part (at least 0.1 s). Nothing is cut; one Undo removes them all. Also in the clip's right-click menu under More.
- Voice effect presets (AUDIO-010): Voice Radio, Voice Telephone, Voice Underwater and Voice Robot under Effects > Sets. They use the existing High Pass, Low Pass, Reverb, Pitch and Delay filters, so every value can be changed afterwards. Measured in the Windows audio test.
- Fixed: Ctrl+R (Speed/Duration) and Ctrl+L (Unlink Audio) did nothing as keys because they were only in the right-click menu; they are now also in Timeline menu > Edit.
- Timeline: dragging a clip a little above the top video track (onto the ruler is enough) now puts it on a new video track, and a badge on the clip says "New video track" before you let go. Before, tall tracks needed a drag of half a track height. The same goes for audio below the bottom track.
- Left side is one panel; pick Media, Effect Controls, Properties or Stickers from the tabs on top (owner request). Panel tabs everywhere are on top, as in Premiere. Layout version 6 applies this once.
- Fixed: double-clicking a sound in Stickers could freeze the app: the preview output now closes before the sound opens in the player.
- Default shortcuts now follow Premiere Pro (Windows): Export Ctrl+M, Import Ctrl+I, New Project Ctrl+Alt+N, Speed/Duration Ctrl+R, Snap S, Lift ;, Extract ', Overwrite ., Unlink Ctrl+L, Deselect All Ctrl+Shift+A, next/previous edit Down/Up, nudge Alt+arrows, markers Shift+M / Ctrl+Shift+M, Zoom to Sequence \\, Select Clip at Playhead D, Maximize Frame `. Full list and what moved: docs/design/KEYBINDINGS.md.
- Shortcuts follow Premiere: A = Track Select Forward Tool, B = Ripple Edit Tool. Append and Overwrite stay in the Timeline menu without a key.
- Timeline: Slide Tool (U, Premiere): drag a clip along the track; the clip before it gets longer or shorter and the clip after it starts earlier or later, so nothing else moves. A white frame previews the new place. Needs clips or gaps on both sides (no transitions).
- Timeline: Slip Tool (Y, Premiere): drag a clip to change which part of its source it shows; position and length stay. One undo step. Clip effects keep their place on the timeline.
- Timeline tools: Ripple Edit Tool (trim an edge, later clips follow) and Rolling Edit Tool (N; move a cut between two clips, nothing else moves). They use the existing Shift / Ctrl trim behaviour, so the tools only save holding a key. In the tools menu button with Track Select, Hand and Zoom.
- Program monitor: Premiere-style playback resolution button (Full, 1/2, 1/4, 1/8) for smoother preview on heavy footage. It only changes the preview; export always uses the project resolution. The Player > Preview Scaling menu still offers fixed sizes.
- Timeline tools: Track Select Forward Tool (Premiere): click a clip to select it and everything after it on all tracks; Shift+click keeps to one track. No default key yet (A is Append). Track Select, Hand and Zoom share one toolbar button with a menu, so the toolbar stays short.
- Timeline tools (Premiere): Hand Tool (H) drags to scroll the timeline; Zoom Tool (Z) zooms in where you click, Alt+click zooms out. Lift no longer uses Z; it keeps Delete / Backspace.
- The main window opens maximized on first launch (as Premiere does) and when the saved window no longer fits the screen. Fixes the Program monitor running past the right edge on 1024 px screens: the default window was wider than the screen.
- Clip menu: "Apply Copied Filters" is now "Paste Attributes" (Ctrl+Alt+V, as in Premiere). It also works after copying a clip with Ctrl+C: the effects of the copied clip are applied to the selected clips.
- Timeline tools (Premiere): Selection Tool (V) and Razor Tool (C) in the timeline toolbar. With the Razor Tool, clicking a clip cuts it at that point (a white line previews the cut). Plain C / V no longer copy / paste; Ctrl+C / Ctrl+V do.
- Fixed: after removing a track (for example undoing a drag to a new track) the timeline clips could stay scrolled out of line with the track headers.
- Redo also responds to Ctrl+Shift+Z on Windows (Premiere Pro habit); Ctrl+Y still works.
- Clip right-click menu: Speed/Duration... (Premiere name) opens Properties with the Speed box focused.
- Effect Controls toolbar: Move Up / Move Down buttons hidden; effects are reordered by dragging them in the list (less clutter).
- Fixed: a long player status message (even after fading out) could widen the Program monitor past the window edge on small screens.
- Media panel empty state reads "Import media to start" with a one-line hint (Premiere Project panel style) instead of four paragraphs of playlist help.
- Home Recent list shows each project's last modified date and time under its name (Premiere Home style).
- Effect Controls stacks the effect list above the selected effect's settings (Premiere style) unless the panel is at least 700 px wide, so settings are no longer cut off in the narrow left column.
- Default layout: the audio meter now sits beside the timeline (as in Premiere), so the Program monitor uses the full width of its column. Layout version 5 applies this once.
- Player tabs use Premiere names: Source and Program (was Project), with tooltips.
- Media panel toolbar (Premiere Project panel style): Import Media, New Bin and Remove only; Append and Update stay in the panel menu.
- Effect Controls quick effects (Premiere-like essentials): Motion, Opacity, Crop and Basic 3D buttons at the top add the effect to the selected clip in one click, or select it when the clip already has it.
- Timeline panel lock (owner request): the Timeline panel cannot be dragged or floated until you right-click its title and choose Unlock Panel. View > Lock Timeline Panel toggles it too; the choice is remembered.
- Repository structure, project rules (`AGENTS.md`, `CLAUDE.md`) and design/architecture/research/test documentation.
- Technical foundation decision ADR-0001: fork of Shotcut (Qt 6 + MLT).
- Shotcut upstream imported at `app/` (commit `5364ad6b`, 2026-12-05) with `git subtree --squash`.
- Branding: display name “Patti’studio”, technical id `pattistudio` (executable, settings, AppData).
- Windows CI build (MSYS2 UCRT64) producing a portable folder artifact.
- Engine render test `tests/engine/test_render_pipeline.py`.
- Patti’studio logo as Windows executable icon, window icon and splash screen.
- “Patti'studio Presets” in New Project video modes; default 1080p 60 fps.
- Red / dark red / gray / black theme (UI-004).
- Premiere-style shortcuts and “Magnetic Timeline” switch (UI-005, TIMELINE-001).
- Default Editing layout: media left, player center, properties/filters/export right, timeline bottom (UI-002).
- “Patti’studio” export presets: H.264 High Quality, H.264/H.265 NVIDIA NVENC, Fast Draft (RENDER-001); `tests/engine/test_export_presets.py`.
- Five one-click effect presets (Filters panel, “Patti'studio …”): Camera Shake, RGB Split, Glitch, Glow, Vignette (FX-001); `tests/engine/test_effect_presets.py`.
- Transition render test `tests/engine/test_transitions.py` (dissolve, wipes, iris); zoom and flash transitions recorded as gaps (FX-002).
- “Patti'studio Zoom Punch In” and “Patti'studio Flash In” start-of-clip effects (cover zoom/flash transitions, FX-002).
- Minimal line icon theme (Lucide, ISC) and compact toolbar (UI-004).
- “Peak Limiter” audio filter (FFmpeg alimiter) so a limiter exists on Windows (AUDIO-001); `tests/engine/test_audio.py` (volume, fades, normalize, limiter).
- `tests/engine/test_export_formats.py`: H.264, H.265, AV1, ProRes, VP9 WebM, ProRes 4444 alpha, GIF, MP3, WAV, PNG sequence (RENDER-002).
- Editing is locked while an export runs, unlocked on finish or stop (RENDER-003).
- Jobs panel shows measured export speed (fps) and frame count (RENDER-004).
- Title presets: Title Center, Lower Third, Caption; Patti'studio presets start in Effects favorites.
- Windows build ships the swh LADSPA audio plugins (112 filters: compressor, limiter, reverb, EQ, pass filters…) (CORE-004).
- Collapsible side panels: toolbar buttons and Shift+F7 (left) / Shift+F8 (right) hide the panels so the preview grows; the same panels come back (UI-002).
- Focus Preview (Shift+F9, toolbar): hides or shows both side panels at once (UI-002).
- Uncluttered default layout (Premiere/CapCut-like): Media + Stickers (emoji elements) left, Properties + Effects right, only the Timeline at the bottom. Keyframes opens from a new button in Effects or when a parameter's keyframes are turned on; Export, Jobs, History, Markers, Files and the audio meter start hidden (View menu). Earlier alpha layouts are moved to this default once (UI-002).
- Quieter visuals: panel title pills (Properties, Effects) are dark gray with a thin red outline; home screen cards are gray; selected track heads use dark wine/gray; no empty status dot under the player (UI-001/UI-002).
- Compact track heads at the default height: per-track gain slider and meter only on tall tracks, volume through the speaker popup (UI-002).
- Effects panel has a Keyframes button that opens the hidden Keyframes panel (verified on Windows CI, SCREENSHOT1C) (UI-002).
- Choosing a Patti'studio NVENC export preset checks the NVIDIA encoder once and shows a status message pointing to the CPU preset if it does not work on this PC (RENDER-001).
- Export panel opens with only the Patti'studio and Custom presets expanded; the long Stock list is collapsed until opened or searched (UI-002).
- Basic 3D video filter (Swivel, Tilt, Distance to Image), Premiere-style, built on frei0r Corner Pin; `tests/engine/test_basic3d.py` (FX-003).
- Premiere-like default layout: Media/Stickers top left, Effect Controls/Properties bottom left, Program monitor top right, Timeline under the monitor, audio meter at the right (layout version 3) (UI-002).
- Speed field shows 1 / 1.5 / 2 instead of 1.000000 and accepts 1,5 or 1.5 (UI-002).
- Clip menu: Unlink Audio (was Detach Audio) near the top; rarely used commands under More (UI-002).
- Dragging a video clip above the top video track (or an audio clip below the bottom audio track) and releasing puts it on a new track, as one undo step (UI-002).
- Home screen: red New Project button, Open Project button, wider Recent list (UI-001).
- Media panel type filters (video, audio, image, other) are compact icon buttons (UI-002).
- Windows CI uses a compiler cache (ccache); the version string is only defined on the 3 files that read it so rebuilds can reuse the cache.

### Changed
- AI API key is stored in Windows Credential Manager instead of the registry; old keys are migrated (AI-001).
- Online upgrade check disabled at compile time (`SHOTCUT_NOUPGRADE`); updates are manual.
