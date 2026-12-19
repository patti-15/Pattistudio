# Changelog

All notable changes to Patti’studio. Format: Keep a Changelog. Versions follow the roadmap (0.1 = Alpha).

## [Unreleased]

## [v0.1.500](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.500) — 2026-12-19

### What's new

- Five new atmosphere effects for cinematic backgrounds: Fog Drift (slow, drifting fog), Particles (embers, sparks, dust, snow or magic motes), Color Light (a soft coloured spot light), Side Fade (darkens one side of the picture so a character stands out) and Rune Circle (a rotating magic circle, flat or tilted on the floor). Every colour can be changed, and the main settings can be keyframed.
- Seven ready-made looks built from them: Class Reveal, Ember Glow, Mystic Fog, Arcane Circle, Floor Sigil, Snowfall and Character Spotlight. Find them under Empatti, Epic Trailer and Particles in the Effects panel.

## [v0.1.494](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.494) — 2026-12-19

### What's new

- **Before/After stat cards.** Turn on *Show the change* (Bars page) and each stat moves from its Before value: a thin trace stays at the old level, a gain fills in green, a loss turns red, then retracts with sparks, and a signed difference (+0.5, −1.0, 0.0) appears by the arrows.
- **Poll cards.** *Hide the values* shows "?.?" over empty bars, each question mark lighting up in turn: a card that waits for the community's votes, with nothing given away.
- **Segments bar effect.** Ten separate cells (or any number up to 20); 7.5 of 10 lights seven cells and half of the eighth.
- **Seeker theme** for stat cards: a dark panel with a thin metal edge and violet light, silver text, gold numbers, buff green and nerf red. New *Metal edge* panel style and a one-time *light pass* across the card when the bars are full.
- **Dagger Slash** cut: a violet blade stroke cuts across the shot, a crimson one crosses it, and the picture slides apart along the cuts into the next shot, which slides back together as the light fades.
- **Shadow Fog** cut (stealth cut): violet smoke closes in from the edges with a soft, drifting edge; the cut happens under the thickest fog and it clears on the next shot.
- **Target Lock** sticker: thin crimson corner brackets close in on a target, snap shut with a flash and hold (pair it with the new Target Lock sound).
- **Ten new sounds**, synthesized by Patti'studio (no licenses needed): Heartbeat, Reverse Whoosh, Dagger Swish, Deep Impact, Target Lock, Magic Sweep, Shadow Whisper, Rise Tone, Fall Tone and UI Click.
- **Seeker text presets** under Empatti: Chapter Card (the picture blurs and dims under CHAPTER 02 / 5V5 ARENA / THE BATTLE EXPANDS), Chapter Tag, Rating Line (ARENA • 8.5 → 9.0), Replay Tag with a blinking dot, and Final Question (SO… then HOW GOOD IS SEEKER? over a dimmed, blurred frame). Every word is editable.
- The Empatti section also lists Dagger Slash, Shadow Fog, Target Lock and the new sounds.
- Small pixel-art icons and sprites on cards now stay crisp when enlarged.

## [v0.1.488](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.488) — 2026-12-19

### What's new

- New cut transition: Warm Leak. A wide, soft amber light drifts across, swells over the cut so the clips swap under it, and drifts away with a fainter rose band trailing it (light leak, a popular 2026 edit style).

## [v0.1.485](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.485) — 2026-12-19

### What's new

- Low HP Warning pulses like a heartbeat: the edges darken softly and flush red on each beat, and the warning sits on a dark plate.
- Trailer Title's second line (COMING SOON) is bigger and white, and rises into place, so it reads on bright game frames.
- Round Start's FIGHT! is white on a red plate, so it reads on any game colour.

### Fixes

- Glow and the presets that use it (Glow, Dreamy Glow, Neon Night, Golden Hour, Cinematic Impact, Logo Neon Flicker) play 2 to 3.5 times lighter. The glow now fades out softly and round, with no square edges.
- Cinematic Impact and Logo Neon Flicker fade their glow in and out smoothly instead of flashing the whole picture brighter for a frame.
- Skill Spotlight no longer slows down the rest of the clip after its 3 seconds (its spotlight mask stopped costing about 40 ms a frame once the effect ends).

## [v0.1.473](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.473) — 2026-12-19

### Fixes

- Light Sweep plays about 3x lighter while it runs, with the same look (the band of light is drawn in one pass instead of through a mask).

## [v0.1.469](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.469) — 2026-12-19

### What's new

- Two new cut transitions: Film Burn (the picture burns into warm orange light and the next clip develops out of it) and Stretch (the picture stretches sideways into the cut and the next clip snaps back). Find them in Transitions or search for “featured”.
- Lower Third now slides in from the left and Title Center fades up into place.

### Fixes

- Spin turns the picture round the middle of the frame, never shows a corner (also in vertical projects) and plays about 3x lighter while it runs.
- Impact Cut, Glitch, Chromatic Zoom and Prism Rush no longer show thin one-colour strips at the sides of the picture on the cut.
- Stat cards: Ice theme text has a firmer edge and reads over bright footage. Switching theme no longer keeps the number outline from the previous theme.

## [v0.1.461](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.461) — 2026-12-19

### What's new

- Find the new presets at the top of Effects → Essentials or search for “featured”. Try Prism Rush, Arc Whip and Focus Bloom at a cut. Whip Pan and Slide now blur along the movement. Flash Zoom has a softer highlight.
- Apply Glide or Snap from the clip’s Animation → In or Out menu. Adjust strength and duration in Effect Controls. Recoil Hit adds a short camera kick. Exit previews now play near the end of long clips.
- Aurora and Ember bring two new looks to scoreboards and stat cards. Score changes animate on the scoring side.

### Fixes

- Pattimage keeps your latest edits when you save while reopening the same project. Merge Down now respects each layer’s opacity. Pattimage and Hub reject malformed layer lists while still accepting a valid blank canvas.

## [v0.1.457](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.457) — 2026-12-18

### What's new

- Hits on the beat: Timeline > Markers > Repeat Last Effect on Every Marker (Ctrl+Alt+Shift+E) puts the last hit effect you used (Impact Frame, Flash Zoom In, Hype Word…) or sound on every marker inside the selected clip. Mark Beats first, then one command adds the hit on every beat, as one undo step.
- Y2K Pop look: glossy, saturated colours with cyan shadows, pink highlights and a light colour fringe.
- Cut Out Moving Character: a slider in the box window lets you play through the clip. Where the box slides onto someone else in a crowded fight, draw it again on that frame and the cut-out follows from there. The window also shows how long the cut-out will take.
- Rating Bars: type a new score (for example 6/10 or 4/5) and the lit bars change with it.

### Fixes

- Cut Out Moving Character is about 1.4x faster on 50/60 fps recordings, and its frames take about 50x less disk space while it works.
- Text presets: the drop shadow behind a title now shows the new text after you edit it (before, the old text showed through behind the new one).

## [v0.1.449](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.449) — 2026-12-18

### What's new

- Gaming Toolkit (new "Gaming" panel on the left): the first tool is Animated Path. Draw a route on the player by clicking points or dragging freehand, and it draws itself along the way at an even speed. Choose solid, dashed or dotted, straight or curved, with color, width, glow, outline and an arrow head that can follow the line. Duration, start delay, easing, hold and fades are in Effect Controls, and Reveal progress, width, opacity, position, scale and rotation can be keyframed. The route stays editable and is saved with the project.
- Gaming Toolkit: Callout Builder. Point at a character, item or skill icon with a target (circle, dot, ring or crosshair), a straight, elbow or curved line and a text box. Drag the target, the box and the line's bend on the player; font, colors, border, corners, padding, shadow and glow are in Effect Controls. The parts appear one after another (target, line, box, text) with their own delay and duration, and leave in reverse order. Turn on "Follow a moving target with keyframes" to follow a moving character by hand: the line follows the target while the box stays.
- Gaming Toolkit template: Head to Head. Pick two gameplay videos and set where each player starts and finishes (with frame previews); they play side by side or top and bottom, never stretched, each with its own crop, scale and position. Each half shows the player's name, character or class, an optional picture and class icon, and a timer (like 02:14.35) that runs from the start frame and stops at the finish. A player who finishes first holds the last frame, darker or gray with a "FINISHED" label. An optional results screen shows both times, the difference and the winner (automatic or chosen). Every part goes on its own track and stays editable; settings can be saved as presets and the last ones come back next time.
- Gaming Toolkit template: Cheap / Mid / Expensive. Compare three builds with a video or picture and an info card each: category (green, orange and red by default, names and colors editable), character, class, character picture, equipment screenshot, price and your own stats. Every field is optional. Choose Triple (three columns), Sequential (one build after another) or Comparison cards, and set the background, card color and border, card size, spacing, font, alignment, price format (like "{price} gold") and the intro and outro animations. Every card, picture and video goes on the timeline as its own part, and settings can be saved as presets.

### Fixes

- Dragging the edge of a Freeze Frame clip makes the frozen picture longer and pushes the clips after it. Before, dragging it over the next clip made a crossfade into that clip, so the video seemed to play on.
- Logo animations dropped on a clip start where they are dropped. Before, Logo Slide Through dropped away from the playhead started at the end of the new logo clip, so the logo never showed, and the woosh sound landed at the playhead.

## [v0.1.442](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.442) — 2026-12-17

### What's new

- Full Screen Preview: the button next to Export (or Ctrl+F11) now fills the whole screen with the preview. Space plays and pauses, Right/Left jump 1 second, Up/Down jump 10 seconds, Esc (or a double-click) goes back.

### Fixes

- A picture or logo on a track above the video no longer turns the rest of the picture black: tracks above V1 show what is below them again, and resizing the picture works as expected. Projects saved with the problem are fixed when opened.
- Adding Neon Border, Electric Border or Energy Ring round a logo or picture no longer closes the app.
- Fire, neon and electric outlines follow the shape of a logo even when the PNG has a plain dark background instead of transparency.
- Logo animations dropped on a video clip no longer blur and shrink the video: your logo goes on a track above it with the animation.

## [v0.1.438](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.438) — 2026-12-17

### Fixes

- Freeze Frame no longer gives a black picture on clips that came from a project file or a template: such a clip is now made ready for time effects first, as when a file is opened.

## [v0.1.434](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.434) — 2026-12-17

### What's new

- Three new transitions: Lightning Split, Sun Rays and Bricks.
- Pattimage Filter menu, more like Photoshop: Radial Blur (zoom from the centre), Surface Blur (smooths skin and gradients but keeps edges), Dust & Scratches, High Pass, Find Edges, Emboss, Vignette and Bloom (bright parts glow), each with a strength slider and a live preview. Big layers are worked at a smaller size where it looks the same, so each takes under 0.15 s on a 1080p layer.

## [v0.1.431](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.431) — 2026-12-17

### What's new

- Four new effects: Comic Book, Underwater and Western looks, and the Ultimate Ready hit (a charged-up purple pulse with a small zoom).
- Pattimage, more like Photoshop:
  - Image > Adjustments > Curves (Ctrl+M): set the output at 0, 25, 50, 75 and 100 % for an S-curve or a faded look; the curve stays smooth between the points.
  - Shadows/Highlights: lift dark areas and pull down bright ones without flattening the picture.
  - Channel Mixer (with a Monochrome option for black and white from chosen channels) and Gradient Map (shadow and highlight colours).
  - Auto Tone (Ctrl+Shift+L) and Auto Color (Ctrl+Shift+B), as in Photoshop.
  - Select > Subject: selects the main character of the layer, on this computer (a rough selection around it helps).
  - Curves, Gradient Map and the Auto adjustments are worked out on 8-bit tables, so they take 10 to 80 ms on a 1080p layer and the live preview follows the sliders.

## [v0.1.428](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.428) — 2026-12-17

### What's new

- Six new transitions: Hexagons, Shatter, Starburst, Ripple, Ink Splash and Claw Slash (the Effects panel previews each one).
- Six new effects: Thermal Vision, Vaporwave and Horror looks; Level Up, Headshot and Respawn hits (Headshot and Level Up are also under Trending).
- Pattimage, more like Photoshop:
  - History panel (next to Layers and Channels): every edit is listed by name; click a step to go back to it, and click a later one to go forward again until you make a new edit.
  - Spot Healing brush (J): paint over a spot, a scratch or a small HUD element and it is rebuilt from what surrounds it.
  - Edit > Content-Aware Fill (Shift+F5): select something (a watermark, a logo, a person in the back) and it is filled from its surroundings. Large selections are filled at a smaller scale, so it stays quick.

## [v0.1.422](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.422) — 2026-12-17

### What's new

- Nine new transitions: Slide Down, Flash Zoom, Pixel Glitch, and pattern wipes Blinds, Checkerboard, Diamond, Pixel Dissolve, Spiral and Zigzag (the Effects panel previews each one).
- Five new animated frames that follow a picture's outline or the edge of a clip: Fire Outline (orange and blue flames rising from the line), RGB Gaming Outline (cycles through the rainbow) and Pulse Outline (a heartbeat glow, red and gold).
- Six new effects: Night Vision, Cyberpunk and Retro Arcade looks; Heal Pulse, Shield Hit and Kill Confirm hits (Kill Confirm and Shield Hit are also under Trending).
- Pattimage, more like Photoshop:
  - Gradient tool (G): linear, radial, reflected or diamond, from the colour to clear; Reverse option.
  - Paint Bucket (Shift+G) fills the area of similar colour, with Tolerance and Contiguous.
  - Clone Stamp (S): Alt-click where to copy from, then paint; the offset stays for the next strokes, as in Photoshop.
  - Retouch brush (O): Dodge, Burn, Sponge, Blur and Sharpen, with size, hardness and strength.
  - Image > Adjustments: Brightness/Contrast, Levels (Ctrl+L), Hue/Saturation (Ctrl+U), Vibrance, Color Balance, Exposure, Posterize, Threshold, Photo Filter, all with sliders and a live preview; Desaturate (Ctrl+Shift+U), Auto Contrast and Invert (Ctrl+I) at once. They work inside the selection when there is one.
  - Image Size (Ctrl+Alt+I), Canvas Size with an anchor (Ctrl+Alt+C), rotate the canvas 90 or 180 degrees, flip the whole canvas.
  - Edit > Stroke (inside, centre or outside the selection), Select > Color Range (the foreground colour with a fuzziness), Image > Rotate layer 90 or 180 degrees.
  - Layer > Merge Down (Ctrl+E), Merge Visible (Ctrl+Alt+Shift+E), Bring Forward/Send Backward (Ctrl+] / Ctrl+[) and to front/back (with Shift).
  - Fill selection moved to Alt+Backspace (as in Photoshop); Import layers is now Ctrl+Shift+O.

## [v0.1.415](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.415) — 2026-12-17

### What's new

- Faster overlays: Smoke, Light Leak, Confetti, Explosion, Fire, Bokeh Lights, Neon Border and Electric Border are drawn on a smaller canvas and scaled up, so they cost far less in the preview and the export (Smoke went from about 95 to 17 ms a frame at 1080p, Light Leak from 29 to 9, Neon Border from 26 to 11). They look the same on the timeline.
- Smoke uses fewer, denser puffs with one grey each, which halves its layers.
- Electric Border and Neon Border have far fewer layers: each lightning bolt is one smooth line (no more gaps at its bends) and the soft glow round the edge is a few stacked strokes instead of over a hundred blobs. Frames drawn round a clip with these styles get faster too.
- Name Tag slides in from the left and out to the right, with larger text.

## [v0.1.411](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.411) — 2026-12-16

### What's new

- Cut Out Moving Character is now in Patti'studio: right-click a video clip on the timeline, draw a box round the character, and the character without its background (optionally with an aura) goes on the track above, at the same place. It runs on this computer.
- Pattimage paints like Photoshop: the round brush paints as you drag, with Size, Hardness (soft edges) and Opacity, and a circle shows the brush size. [ and ] change the size (with Shift, the hardness), and Shift-click draws a straight line from the last stroke.
- Pattimage filters ask for their strength with a live preview, and only change the selection when there is one. New: Gaussian Blur and Motion Blur.
- Pattimage zooms in and out at the mouse pointer.
- Pattimage Cut (Ctrl+X) keeps the selected area on the layer and makes everything around it transparent (it is also copied). Image menu: "Crop canvas to selection" (as before, as in Photoshop) and "Crop layer to selection (keep canvas)".
- Your logo keeps its look in logo animations: only the plain background around it is removed. Dark parts inside the logo stay solid, and glows keep their colour over any video. A logo on a white background works too, a dark spotlight behind the logo is removed, and the empty space around the logo is trimmed so the animations size the logo itself.

### Fixes

- Animated frames (Neon Border, Electric Border, outlines) added to a picture now go round the picture itself, also when it is scaled or moved, instead of round the whole screen. They are also about three times lighter on the preview.
- Opacity now works on clips on the bottom video track (V1). Before, a clip there stayed fully visible at any opacity.
- Changing the preview scale (for example from 240p to 480p) now takes effect right away. Before, the preview kept its old size until a restart.
- Logo Neon Flicker: when the logo flickers off it now disappears instead of turning black.

## [v0.1.403](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.403) — 2026-12-16

### What's new

- Studio: text presets look designed instead of plain. Every text plate (Kill Feed, Lower Third, Name Tag, Caption, Match Card, Kill Card, Text Callout, Victory Banner, Score Update, Skill Spotlight, Equipment Reveal) is a layered card with a soft drop shadow and a coloured accent strip; big titles (VS, VICTORY, ROUND 1, CLUTCH, chapter and trailer titles, damage numbers) get a hard drop shadow; Damage Number, Score Popup, Combo Counter, Kill Feed and Caption are bigger. The shadow and strip are ordinary Text filters you can edit or remove.
- Studio: Fire, Explosion, Sparks Burst and Fireworks are redrawn in a clean motion-graphics style. Fire is three layers of licking flames with a glow and embers (it loops). Explosion has a star-burst flash, a shock ring, a fireball that burns away into rolling smoke, and sparks. Sparks and fireworks are curved, glowing trails that fall under gravity. Smoke is fuller and softer, Dust Motes glow at different depths, Hit Marker is bolder with a dark edge, and Confetti has depth (near pieces bigger, far ones smaller) and tumbles more.

### Fixes

- Studio: the update no longer waits forever for "other running programs: pattistudio.exe". Every Patti'studio process that started this window (the startup watchdog, a restart after a language or theme change) is ignored, the name check ignores upper/lower case, and the waiting dialog has a new **Close them and install now** button that closes the other Patti'studio windows, Patti Hub and Pattimage (after asking) and installs at once. The log names each process the update waits for.

## [v0.1.397](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.397) — 2026-12-16

### What's new

- Studio: Neon Border, Electric Border, Energy Ring and the Electric / Neon Outlines work two ways. Drop one on a clip (or select the clip and click the card) and it becomes that clip's effect, drawn round the clip: round a logo's or character's edge, or round the edge of a video. Drop it beside the clips (or with no clip selected) and it is its own layer over the whole video. The clip effect is called Animated Frame in the clip's effects and can be removed there.
- Studio: a new **In & Out** chip in Effects gathers the clip entrance and exit animations (Zoom Blur In, Spin Blur In, Flash Zoom In, Zoom Punch In, Flash In, Spin In, Out Reveal, Blur In/Out, Flash In/Out, Fade In/Out). Before they were only under All effects.
- Studio: Energy Ring is redrawn: a white core flash, a glowing shock ring with a soft inner glow, a slower blue ring and sparks shooting out (it was a ring of soft dots).

### Fixes

- Studio: Opacity works on the bottom track: a clip at 43 % shows at 43 % over black in the player and in MP4 exports (before, anything above 0 % looked like 100 %). Projects saved earlier are fixed when they open; exports with transparency (PNG, ProRes 4444, WebM alpha) keep a transparent background.
- Studio: the update installs again instead of waiting forever for "other running programs: pattistudio.exe". That was Patti'studio's own startup watchdog (a hidden helper that restarts the editor if it crashes on startup); it is no longer counted. A copy left running in the background without a window is ended before the update installs, and a second open Patti'studio window is named as such, so you know which one to close.
- Studio: the logo animations now bring your logo. The first time, they ask for your logo file (the same logo Pattimage uses); a dark background round it is made transparent, and the logo goes on a track above the video at the playhead with the animation already on it. The My Logo card in the Logo chip changes the logo. A selected image clip still gets the animation itself.
- Studio: a cut transition is now one see-through box centred exactly on the cut, half over the end of the first clip and half over the start of the second (before, a small red button sat on the second clip only). Click the box to change the speed or remove it. Dissolve, Wipe and the other overlapping transitions are drawn see-through too.
- Studio: Light Sweep no longer shows the first clip again behind the band: the band of light widens into a white-out on the cut and the second clip comes out from under it.
- Studio: Mask Reveal opens the second clip over the first in a rounded box from the middle of the frame (before it went through a black screen).
- Studio: a new scoreboard (or stat card) comes with Size, Position & Rotate: drag it in the player to move it or resize it, or type the values in Effect Controls. Score changes and Edit keep the position.
- Studio: the Razor tool snaps to the edges of clips on other tracks, to markers and to the playhead when the cut line is close (the line turns yellow); hold Alt to cut anywhere. Trimming a clip snaps to the clips above and below in Ripple mode too, and a guide line shows where it snapped.
- Studio: titles in the Empatti, trailer, HUD and logo presets are bold again. Their font weight was written in an old format that the Qt 6 text engine reads as thin text.
- Studio: Equipment Reveal no longer shrinks the picture (black edges showed round it); Damage Zoom's damage number and Skill Spotlight's skill name are bigger, and Score Update, Skill Spotlight and Equipment Reveal put their text on a dark plate so it reads on any scene.

## [v0.1.387](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.387) — 2026-12-16

### What's new

- Studio: logo animations. Put your logo (a PNG) on a track above the video and add Logo Slide Through (flies in with motion blur, shines, flies out over a cut), Logo Slam, Logo Glitch, Logo Neon Flicker, Logo Spin Reveal or Logo Corner Watermark; each starts at the playhead and brings its sound. They are under the new Logo chip in the Effects panel, with the Light Sweep and Mask Reveal cuts and the Neon and Electric Border overlays.
- Studio: Electric Outline and Neon Outline in the Logo chip of the Effects panel. Select your logo (or a cut-out character PNG) on the timeline and pick one: crackling lightning or a neon line with light chasing round it follows the picture's outline, letter by letter, on a looping track above it. Blue, purple, gold, green, pink and cyan.

## [v0.1.383](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.383) — 2026-12-16

### What's new

- Pattimage: the moving-character cutout can also add a fire aura (fire, blue, green or purple flames) that follows the character.
- Pattimage: Logo animation has a Fire Burst style: the logo rises out of flames in the accent's colour (gold and red give classic fire, blue, green and purple give magic fire), then both burn out.
- Pattimage: Cut out a moving character has a "Check the cut on this frame" button that shows what will be kept before the whole clip is processed.
- Studio: Elements > Overlays has Neon Border (a neon tube round the picture with two bright comets chasing along it) and Electric Border (jagged lightning crackling along a flickering blue frame). Both loop and sit on a track above your video; they are also in the Empatti chip of the Effects panel.
- Studio: Empatti Motion Pack presets Before After Transition (grey with BEFORE up to the playhead, then a flash and a small punch into full colour with AFTER) and Rating Bars (a stat name, ten bar slots filling one after another and a score; delete bars for a lower score). The labels are editable.

## [v0.1.377](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.377) — 2026-12-16

### What's new

- Pattimage: six more Empatti templates: Which Is Better? (class comparison with stat bars), Best Books, Solo Dungeon, Arena Highlights, Worst Class?, 1v1 Tournament and Amplification Before & After.
- Pattimage: File > Animated frame (electric, fire) puts crackling lightning, rising flames with embers, or a neon line with light chasing round it around the selected layer's outline (a character, an icon or a whole picture). Five lightning colors, four fire colors, strength and loop length, with a preview; it saves a looping clip with transparency for a track above your video.
- Pattimage: File > Logo animation turns your logo into a transparent clip: Slide Through (flies in with motion blur, shines, flies out), Punch In (lands with a shock ring), Glitch, Neon Reveal (a neon line draws the outline, then the logo lights up), or a Corner Watermark with a passing shine. With "Cover the cut" a slanted panel fills the picture in the middle, so the clip works as a logo transition on a cut. A logo on a dark background gets its background removed, glow kept. Layer > Add my logo puts the same logo in the corner of a thumbnail.
- Studio: Empatti Motion Pack presets Damage Zoom (punch-in with shake and a floating damage number), Victory Screen (darkens, VICTORY slams down, GG follows), Skill Spotlight (dims and greys everything outside an oval you move onto the skill, with the skill name), Score Update (the tournament score pops in at the top) and Equipment Reveal (the item comes out of the dark, flashes and pops while NEW ITEM drops in). The texts are editable.
- Studio: the Sounds page in Elements has groups (Whoosh, Impact, Bass Hit, Magic, Level Up, Failure, UI Click, Rising Sound, Victory, Glitch, Other) so the right sound is quicker to find.
- Studio: a new Empatti chip in the Effects panel gathers the Empatti Motion Pack (VS Impact, arrows, Damage Zoom, Equipment Reveal, Skill Spotlight, Focus Blur, Score Update, Victory Screen, Chapter Title Blur), the Light Sweep and Mask Reveal cuts and the matching sounds.
- Pattimage: new Lightning and Flames layer styles draw crackling lightning or rising flames round a character or a title, behind it, in any colour; Seed gives another shape. They sit with the other effects in Layer Style and save with the document.
- Studio: three Empatti looks for the Stat Card and its series: Empatti green, Death Knight purple and Inferno.
- Pattimage: File > Make another format turns the open design into a YouTube Shorts / TikTok cover (1080 x 1920) or a square post: every layer is scaled and centred and stays editable, and the empty space gets a blurred, darker copy of the picture.
- Pattimage: Layer > Quick style gives a title or a character a whole Empatti look in one click: Legendary Gold, Empatti Neon, Ice, Fire (with flames), Electric and Death Knight (with lightning). Everything stays editable in Layer Style; lightning now runs round every letter of a title.
- Pattimage: Cut out a moving character can add a lightning aura (blue, green, purple or gold) that follows the character.
- Pattimage: New from Empatti template opens a gallery with a picture of every template; double-click one to start.
- Patti Hub: Quick Create opens an Empatti template, the logo animation or the moving-character cutout in Pattimage in one click.
- Pattimage: the Export window shows how big the file will be as PNG, JPEG and WebP, and updates while you change the size or quality.

### Fixes

- Pattimage: Suggest from video and Cut out a moving character open videos in folders with Turkish letters (ü, ş, ğ…) on Windows, and the cut-out frames are saved there too (OpenCV alone cannot use such paths).

## [v0.1.362](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.362) — 2026-12-16

### What's new

- Pattimage: File > New Tournament Bracket builds a BO3 or BO5 bracket for 2 to 8 players from their names and the scores so far: winners in green, the champion in a gold box, every name, score and box an editable layer.
- Pattimage: Animate in Studio has motion styles (Smooth, Snappy, Bounce, Elastic) and an optional light sweep that crosses the picture after the last layer lands.
- Pattimage: File > New VS Screen fills the Tournament VS template from the two players' names, class and books and the episode; centered titles stay centered.
- Studio: every keyframe type in the Keyframes menu (Ease In, Ease Out, Ease In/Out with Sinusoidal to Bounce, Hold, Linear, Smooth) shows a picture of its curve, so Back, Elastic and Bounce can be told apart before choosing.
- Pattimage: Amplification Counter > Suggest from video finds the sudden flashes in a recording (on this computer, nothing is uploaded) and adds them as events to check; you set success, gold and signs.
- Pattimage: Layer > Add Empatti background puts one of ten drawn backgrounds (Dark Green, Purple Magic, Red Fire, Blue Ice, Golden Legendary, Dark Arena, Dual Color VS, Radial Light, Motion Blur, Fantasy Particles) under the other layers, at the canvas size.
- Pattimage: five more Empatti templates on the new backgrounds: Strongest Class?, New Update, Equipment Showcase, Grand Final and Best Build.
- Studio: Empatti Motion Pack presets Buff Arrow Pop, Nerf Arrow Pop, VS Impact and Chapter Title Blur in the Effects panel (the arrows and titles are editable text).
- Pattimage: Layer > Remove background (auto mask) cuts a character out of its background on this computer and puts the result in the layer's mask, so the picture stays untouched: fix the edges with the mask brush, or Remove mask to undo. A selection around the character helps.
- Pattimage: File > Cut out a moving character… follows a character you box on the first frame through a short clip and removes the background on every frame, on this computer. The result is a transparent video (or PNG frames) to drop on a track above the gameplay in Patti'studio.

### Fixes

- Patti Hub and Pattimage now check for updates when they open. When a newer version is out they offer to open Patti'studio, which downloads, verifies and installs it.

## [v0.1.359](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.359) — 2026-12-15

### What's new

- Studio: Light Sweep and Mask Reveal cut transitions. Light Sweep sends a slanted band of light across the cut; Mask Reveal opens the next clip from a growing round window out of black. Both are in the Effects panel's trailer kit and the transition menu.
- Pattimage text: Perspective and Tilt lean a title into the distance (right or left side smaller, or lying on the floor); the text stays editable.
- Pattimage: Layer > Duplicate linked makes a copy that follows the original's text and style (change one, all change), while each copy keeps its own place and size. Layer > Unlink makes it independent again; linked layers show 🔗 in the list.

## [v0.1.357](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.357) — 2026-12-15

### What's new

- Pattimage: File > Animate in Studio turns a thumbnail into a Patti'studio scene: every layer is its own track with keyframes (characters slide in, VS grows into place, titles drop in, the background slowly pushes in). Everything stays editable.
- Pattimage: File > New Buff & Nerf builds a thumbnail from a table of skill changes (old and new value, unit, whether lower is better, icon): percentages, green/red double arrows and neon frames, all editable.
- Pattimage: File > Amplification Counter makes a counter overlay for Patti'studio from your amplification attempts (time, success or failure, gold, signs): level, attempts, successes, failures, gold and signs, with a +10 celebration.
- Pattimage: new Bevel & Emboss, Radial Blur and Chromatic Aberration layer effects.
- Pattimage text: Word colors draws chosen words in their own color (for example BUFF green and NERF red), keeping one editable text layer.
- Studio: Focus Blur preset blurs and darkens everything outside an oval you move on the player (the oval can follow the player with the Motion Tracker).
- Pattimage: new Class Rating template (blue panel, yellow title band, score bars and buff/nerf arrows).

### Fixes

- Desktop tests: the render checks use MLT's melt only, and two dialog tests no longer crash at exit.

## [v0.1.352](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.352) — 2026-12-15

### What's new

- Timeline > Markers > Copy YouTube Chapters copies the markers as a YouTube chapter list (00:00 Title) for the video description, and says when YouTube would ignore it.
- Pattimage: several effects of one kind per layer (for example two glows), each can be switched off, duplicated and reordered; Empatti glow presets; stronger glows with Intensity, Softness and a far color; new Bloom, Light Sweep, Rim Light, Vignette and Directional Blur effects.
- Stat Card: "Arrows from the change" sets every stat's badge from its Before and new value (▲▲ higher, ▼▼ lower, ● same).
- Pattimage: File > New from Empatti template with five 1280 x 720 thumbnail layouts (How Good Is It?, Tournament VS, Amplification, Buff & Nerf, Bookless Tournament). Every part is a layer; gray boxes are placeholders for Layer > Replace image.
- Pattimage: Thumbnail preview shows the YouTube list sizes (320 x 180 and 160 x 90) with a duration badge, the safe area and an A/B comparison with another thumbnail. None of it is exported.
- Pattimage text: Max width makes long names smaller instead of cutting them; the text dialog says when a font is not installed.

### Fixes

- Pattimage: Replace image fits the new picture inside the layer's box instead of stretching it.
- The update no longer installs while a render, export, proxy job or another Patti'studio, Hub or Pattimage window is running. Choose "Install when finished" and it installs once they are done, or "Later".

## [v0.1.339](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.339) — 2026-12-15

### What's new

- Studio can send a full-resolution timeline frame to Pattimage from File → Export. Tagged proxies require the original media.
- Patti Hub now has Shared Images. Open a Studio frame at its native size or start an editable 1280 × 720 thumbnail.
- Pattimage can add a shared image as a layer or send a transparent PNG back to Studio. Choose File → Import Pattimage Artwork in Studio to add it to Media.

### Fixes

- Fixed cumulative duration changes when a replacement proxy is reused for multiple retimed cuts. Preserved original export paths when refreshing proxies.
- Hub reuses unchanged project previews while you search.
- Pattimage skips redundant recovery writes and detects external changes before replacing a saved project.
- Opening a recovery snapshot creates an unsaved copy. Save As protects the recovery folder.

[Windows release checks](https://github.com/patti-15/Pattistudio/actions/runs/49599377030) passed. GitHub's installer size and SHA-256 match the build.

## [v0.1.335](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.335) — 2026-12-15

- Green Screen Removal supports multiple sampled colors. Combined presets share one editable row.
- Volume and Basic 3D keyframes, scoreboard buttons, adjacent clip nesting, animation menus and cut markers.
- Improved drag selection, audio routing, transparent PNGs, single and batch speed edits.
- [Windows release checks](https://github.com/patti-15/Pattistudio/actions/runs/49520748024) passed. Published size and SHA-256 match the build.

## [v0.1.330](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.330) — 2026-12-15

- New Patti Hub and Pattimage branding, app cards, presets and recent project grid.
- Pattimage adds rulers, grid, color and channel controls, live opacity and responsive Fit.
- [Windows release checks](https://github.com/patti-15/Pattistudio/actions/runs/49432007046) passed. Downloaded installer matched the published size and SHA-256.

## [v0.1.326](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.326) — 2026-12-15

- Separate Windows development preview of Patti Hub and Pattimage. Includes
  portable layered projects, editable text, alpha selection, layer styles,
  history and PNG, JPEG and WebP export. Both previews ship in the Studio
  installer with separate Start menu shortcuts.
- [Windows tests and publication](https://github.com/patti-15/Pattistudio/actions/runs/49413646322)
  passed. The downloaded installer matched the published size and SHA-256.

## [v0.1.321](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.321) — 2026-12-14

- Clip Properties now has time entry, stopwatches, diamonds, arrow navigation, keyframe timing and easing. Position, Scale and Opacity share keys. Rotation has its own track.
- Corrected rendered opacity and guarded invalid marker selections. Includes the Scoreboard template from 0.1.317.
- [Windows release checks](https://github.com/patti-15/Pattistudio/actions/runs/49359530419) and downloaded installer SHA-256 verification passed.

## [v0.1.317](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.317) — 2026-12-14

- Scoreboard adds animated digits, two class icons and editable score history in one clip. Use Left +1 or Right +1 at the playhead.
- Player Highlight and Skill Highlight reuse static masks. Track heights, Graphics and Effects track kinds and Pixel Art survive project saves.
- Fixed missing stat card masks and added a warning for conflicting panel shapes.
- [Windows release checks](https://github.com/patti-15/Pattistudio/actions/runs/49349795589) passed. The downloaded installer matched the published SHA-256.

## [v0.1.313](https://github.com/patti-15/Pattistudio/releases/tag/v0.1.313) — 2026-12-14

- New Blur In and Blur Out effects use Gaussian ramps. Existing IIR projects retain their original controls.
- The effects browser caches thumbnails and transition samples. Hidden previews stop decoding. Timeline scrubbing combines rapid pointer moves while preserving the final seek.
- Fixed short Impact Shake clips, the last Beat Loop pulse and motion controls overwriting saved keys.
- [Windows build and installer checks](https://github.com/patti-15/Pattistudio/actions/runs/49267006614) passed, including the old-project update test.

## Earlier releases

- v0.1.307 more template cards (PR #11): `Card::kind` versus (2 mirrored or 3 stacked sides, winner line), verdict (tier letter S-F with `tierColor`, stamp, line), match (players, teams, counting score, winner ribbon) and guest (lower-third name strip); kind-specific Content controls in `StatCardDialog`; each kind keeps its last card (`statCard/last-<kind>`); the browser section is now Templates.

- v0.1.302 stat card fixes (PR #10): the card plays its entrance once, then loops its idle motion every `StatCard::kLoopSeconds` (5 s; all idle frequencies are steps of 0.2 Hz); frames past the first loop are hard links (`framePlan`, copies where links fail), clips up to 180 s, because a qimage sequence wraps past its last file. How Good Is It browser section with a card per theme (`addStatCard(theme)`). Non-editable font combo. Alt+click clips on either track or the track name. Alt+wheel sizes only the track under the mouse (`trackHeightFactors` in timeline.qml). Styles menu (delete, export/import `.statcard.json`) and stat reorder.

- v0.1.297 Stat Card template (PR #9) and favorite stars (PR #8): `StatCard` renderer (`app/src/statcard.cpp`, QPainter, JSON settings in the producer property `pattistudio:statcard`) drawn to a PNG sequence under AppData/statcards on a QThreadPool at up to 30 fps (`frameRepeat` ttl above 31 fps); `StatCardDialog` with tabs for content, text styles, sizes, bars (liquid spring fill), icons and badges, panel and animations, themes and saved styles (QSettings `statCard/styles`), key stat glow; Alt+click on a track header (`TimelineDock::toggleClipToLayerBelow`) clips the track to the card with a hidden `shape` mask filter and a hollow card; `MltXmlChecker` re-renders missing card frames on open. CI test `tests/engine/test_stat_card_clip.py`. Effects browser favorites show a gold star.

- v0.1.285 editing shortcuts (PR #7): Recent and Favorites sections in the effects browser (QSettings `effectsBrowser/recent`, max 24, and `effectsBrowser/favorites`; right-click a card to add or remove a favorite) and Repeat Last Effect (Ctrl+Alt+E, `pattistudioRepeatEffectAction`), which adds the newest Recent pick again.

- v0.1.280 montage effects and text card fix (PR #6): Damage Flash (eq per-channel gamma) and Sniper Scope (vignette + drawbox crosshair) presets; Speed Lines, Hit Marker and Energy Ring overlays and the Hit Marker sound. Text cards never faded and stayed on screen for the whole clip, because qtext ignores the geometry opacity. `mark_active_ranges.py` now writes those keys as the `opacity` property and limits the card to its keys (Kill Card on a 10 s clip: 53 -> 142 fps). Letterbox 2.39 and Cinematic Film draw their bars as drawbox fills instead of qtcrop (42 -> 76 fps, 17.6 -> 23.5 fps).

- v0.1.273 Epic Trailer and montage kit (PR #5): presets from `scripts/elements/make_trailer.py` (Trailer Title, Blackout Drop, Rumble Build, Shockwave Hit, Trailer Grade, Color Isolate Red) and `make_montage.py` (Motion Blur, Edit CC, Invert Hit, Afterimage Hit, Hype Word); cut transitions Trailer Blackout and Invert Flash; sounds Trailer Boom and Riser; an Epic Trailer section in the effects browser. Looks stay in YUV (avfilter.eq, drawbox bars, tmix, unsharp): Trailer Grade 45 fps at 1080p on one core vs 28 with qtcrop bars and 22 with lift_gamma_gain; hits limited to their frames (`mark_active_ranges.py` knows lenscorrection, eq and lagfun).

- v0.1.267 render stress test (PR #4): with a hardware encoder the export renders on cores-1 threads (max 12) instead of cores-2 (max 8) (`exportRenderThreads` in `encodedock.cpp`); new CI step builds a 60 s 1080p60 effect project (`scripts/ci/make_stress_project.py`) and times export, render-only and per-effect speed (`tests/engine/stress_export.py`). Windows runner (4 cores): libx264 export 118 s (30 fps), render only 74 s at 3 threads vs 81 s at 2; slowest effects color grade 54 fps and glow 47 fps, no effect 149 fps.

- v0.1.264 smoother preview (PR #3): `VideoWidget` logs playback timing ("playback:", "seeks:", "slow seek:") and the Windows UI step plays / pauses / steps / shuttles the demo; consumer prefill 8 -> 3 (first frame after Play 0.2-0.6 s -> ~0.1 s on the CI runner); an opened project makes its missing proxies in the background; proxy jobs end with a software decode + libx264 retry when the hardware encoder fails (`ProxyVideoCommand::softwareArgs`, FfmpegJob retries in order). Measured on the runner: reverse play 1.5 -> 31 fps, jumps 300-400 ms -> under 110 ms.

- v0.1.258 overnight performance round (PR #2): zoom / shake without rotation on `qtblend` instead of `affine`; cut transitions and marked presets (`pattistudio:active`, `scripts/elements/mark_active_ranges.py`) cover only the frames they change; animated blurs on `avfilter.gblur` instead of `frei0r.IIRblur` (6-9x faster, no streaks at 0.85); effect try absorbs only filter parameter steps; fixes for clips left zoomed in after shakes, Pixelate cut blocks and Cinematic Impact glow. Benchmarks in `docs/development/PERFORMANCE.md`, tool `tests/engine/bench_effects.py`; new tests `test_fast_motion.py`, `test_active_ranges.py`.

- Proxy editing on by default (proxy/enabled, proxy/useHardware default true; software fallback stays); proxies follow the preview quality. Overlays try / add over the video on the timeline (`TimelineDock::addOverlayAt`).
- Preview quality menu on the player (Low 240p / Standard 480p / High 720p / Full); default preview scale 480p.
- Owner feedback 2026-12-11: effect tries no longer stack (undo steps the effect's panel pushes right after it is added now belong to the try); Alt + wheel sets the track height; transition cards can be dragged onto a cut; first-run background probe turns on a working hardware encoder (NVENC, Quick Sync, AMF), parallel export processing on by default, H.264 Best (CPU) preset=fast, H.264 Intel / AMD presets.
- Color grade looks (`scripts/elements/make_grades.py`): Teal & Orange, Bleach Bypass, Cold Blue, Golden Hour, Faded Matte, Letterbox 2.39.
- HUD presets (`scripts/elements/make_hud.py`): Kill Feed, Combo Counter, Low HP Warning, Score Popup, Victory Banner, Round Start; Text: Simple with keyframed geometry, anchored at the playhead, with previews.
- Beat sync: Timeline > Markers > Mark Beats finds the tempo of what is heard under the selected clip (`BeatDetector`) and adds a marker on every beat (every fourth brighter); Split at Markers cuts the selected clip at every marker inside it, one undo step.
- Cut transitions Impact Cut, Chromatic Zoom (`frei0r.rgbsplit0r`), Pixelate (`frei0r.pixeliz0r`) and Strobe Cut; Speed row (Fast 0.2 s / Normal 0.33 s / Slow 0.6 s per side) in the Transitions section, saved as `timeline/cutTransitionLength`. Engine test `tests/engine/test_cut_transitions.py`.
- Gaming Impact presets (`scripts/elements/make_gaming.py`): Cinematic Impact, Impact Frame, Chromatic Hit and Whip Blur Hit play at the playhead with a sound; Echo Trails (`avfilter.lagfun`) and Chromatic Aberration (`avfilter.rgbashift`) looks.
- Hit Stop time effect (`pattistudioHitStop`): holds the hit frame 2-12 frames through the Time Remap map, then plays on at normal speed; the engine time remap test covers it.
- Intro presets (Zoom Blur In, Spin Blur In, Flash Zoom In, Shake Blur Hit) in Trending; Spin Blur In zooms just enough per frame to keep the corners covered.
- Fixed: the app hung on its splash at start (the Effects panel reached MainWindow::singleton() while the main window was being built).
- Effects panel: CapCut-style cards with sections, hover previews and try-in-player (Keep / Remove).
- Effects panel previews are ready-made WebP clips (`app/elements/previews`, made by `scripts/elements/make_previews.py` on a drawn sample scene); the panel no longer renders previews with melt in the background. A try is removed after it plays unless kept.
- Cut transitions (zoom, spin, whip, slide, flash, dip, blur, shake, glitch) and luma wipes from the Effects panel.
- Looks presets: Cinematic Film, VHS Retro, Dreamy Glow, Neon Night, Glitch Burst, Black & White Film, Strobe (`scripts/elements/make_looks.py`).
- Sound FX section in the Effects panel.
- Zoom: Beat Sync with beat detection (`app/src/beatdetector.cpp`).
- Overlays loop so they can be stretched; combo sounds are now bundled (they were git-ignored).

### Added
- Update window (owner request: the update prompt appeared in the middle of work and the app closed): when Patti'studio opens, it shows "Checking for updates..." with a progress bar. If it is current, it says so and closes by itself after a few seconds. If there is a new version, it shows the version, the download size and time, and what's new, with Update Now and Later. Update Now shows the download progress, speed and time left, checks the file, installs and opens Patti'studio again. Release notes come from `docs/release-notes/next.md`.
- Fixed (owner report): after Ctrl+Z the picture went back but Position, Scale, Rotation, Opacity and the Adjust numbers in Properties kept the new values. They now follow every undo and redo.
- Chroma key (owner report: "not sure it works"): searching "chroma" (or "green screen", "yeşil ekran") and pressing Enter now adds Chroma Key: Simple instead of Chroma Hold, which only keeps one color and does not remove the background. A new engine test keys a green screen on V2 over V1 with both keyers.
- Colored marker keys (Warspear workflow, step 1): press 1 for a red Highlight marker, 2 for a yellow Skill marker, 3 for a blue Comment marker and 4 for a green Match Start marker, also while the video plays. Pressing a key on an existing marker changes its color. The markers are numbered per kind (Highlight 1, Highlight 2 ...), so the Markers panel search lists one kind; Shift+M / Ctrl+Shift+M jump to the next / previous marker. The playlist's Select Clip 1-4 lost their default keys (they can be set again in Keyboard Shortcuts).
- Pixel Art Project (step 2): Settings > Interpolation > Pixel Art Project (Sharp Scaling) is saved with the project. When on, the player and the export scale with nearest neighbor, so zoomed-in pixel-art games stay sharp instead of blurry.
- Combined presets at the playhead (step 4): a filter set can now carry `pattistudio:anchor=playhead`, `pattistudio:lead` and `pattistudio:sound`. Adding it plays its keyframes at the playhead instead of at the clip start, adds its sound effect there on a free audio track, and is one undo step. Three combos use it: Critical Hit (punch zoom, shake, white flash, Impact Hit sound), Impact Shake and Crit Pop (pulse zoom and a ding). Four new sounds made for Patti'studio by `scripts/elements/make_sounds.py` (synthesized, no samples): Impact Hit, Critical Ding, Rewind and Slow Down.
- Game text and cards (step 7): Kill Card ("CRITICAL!" pops in with a ding), Text Callout (yellow note box), Damage Number (rises and fades), Match Card (banner slides down from the top) and Name Tag. They play at the playhead like the combos; change the text and the place in Effect Controls (Text: Simple). They are in a new "Game Text & Cards" folder. Saving a filter set ("Save a filter set" in Effect Controls) from a clip with a combo or card keeps it a combo: the saved preset plays at the playhead again, with its sound.
- Speed Ramp and Freeze & Replay (step 6): Speed Ramp has three styles (slow-mo on the moment, fast then normal, normal then fast) with smooth ramps; Freeze & Replay freezes at the moment, rewinds and replays the last seconds in slow motion. The moment is the playhead when the effect is added ("Use Playhead as the Moment" moves it). They add the Slow Down or Rewind sound on a free audio track. Both write the time map of MLT's Time Remap, so the clip keeps its length. The Effects panel now also lists time effects (Time Remap, Speed Ramp, Freeze & Replay).
- On-screen box tools (step 5): Zoom Focus (click Edit Focus Box, drag the box over what should fill the screen, Done; eased zoom in and out, optional whole-number zoom for pixel art), Player Highlight (darkens everything outside an oval you move on the player) and Skill Highlight (darkens and grays everything outside it). The Effects panel now lists presets too: Game Combos & Highlights first, then My Presets (filter sets you saved).
- Export presets (step 3): the Export window has a Preset row with YouTube 1080p 60 fps, YouTube 1080p 60 fps (NVIDIA, fast) and YouTube 1440p 60 fps (YouTube streams 1440p uploads at a higher quality, which helps pixel art). Changing a setting by hand switches back to Custom.
- Trending effects (owner request: effects used in modern short-form edits): Zoom: Punch In, Zoom: Pulse (Beat), Zoom: Out Reveal, Zoom: Slow Push (Ken Burns), Camera Shake, Shake: Impact, Flash: White In / Out, Blur: In / Out, Zoom: Beat Loop (a pulse on every beat), Zoom: Spin In, Swing (Tilt) and Cinematic Bars. They are the first folder of the Effects panel; each has only Strength and Duration, and the keyframes are written for you (the Duration ones play at the start or end of the clip).
- Scrubby numbers like Premiere (owner request): press on a number (Position, Scale, Rotation, Color values, and the number boxes in Effect Controls) and drag right to raise it or left to lower it; Shift is 10x faster, Ctrl is finer. A click without a drag still lets you type.
- Timeline magnet (owner report: snapping was unreliable): a dragged clip now snaps its nearer edge to the nearest clip edge on any track, the playhead, a marker or the start, and a yellow guide line shows where it snapped. Trimming snaps from a little farther away. Alt while dragging still turns snapping off.
- Lighter playback (owner report): the monitor previews at 540p by default (Player > Preview Scaling changes it); exports are always full resolution.
- Effect previews are bigger, show a representative still for the trending motion effects, and render in a separate process, so an effect that crashes the engine can no longer close the app (owner report: the app closed while a Particles preview loaded).
- Fire, Smoke & Particles (owner request): twelve full-frame overlays made for Patti'studio: Sparks Burst, Explosion, Fireworks, Fire, Smoke, Snow, Rain, Confetti, Floating Hearts, Light Leak, Bokeh Lights and Dust Motes. They are the first folder in the Effects panel (with an animated preview) and a new Overlays page in Stickers. Drag one onto a track above the video, or double-click it to open it in the player. The animations are computed by `scripts/elements/make_overlays.py` (no third-party assets) and play with transparency.
- Fixed (owner report): lowering Opacity (or Position, Scale, Rotation, Brightness, Contrast, Saturation, Volume) in Properties jumped back to the old value. Each change added another copy of the effect whose panel then reset it; now the clip's existing effect is changed.
- Effect Controls: Delete (or Backspace) removes the selected effects; Ctrl+click, Shift+click or dragging over the list selects several. Press and hold an effect to reorder it. The remove button removes all selected effects.
- Crop works like Premiere (owner report): the new Crop effect (also the Crop button in Effect Controls) cuts Left, Top, Right and Bottom in percent and the picture stays where it is; the cut edges are transparent. The old "Crop: Source" (which re-centers the picture) stays in the effect list.
- Effects panel: selecting an effect shows a preview of it on the current monitor frame before it is added.
- Properties: the clip name is in the panel's title bar next to "Properties" and can be renamed there.
- Roomier panels: the left panel is a bit wider and, on screens taller than 800 px, the timeline takes a third of the height so Properties and Effect Controls have more room (layout version 9 applies this once).
- Left panel reworked after owner feedback (2026-12-09): the rail has Media (all clips, sounds and images of the project; drag them to the timeline), Effects, Properties and Effect Controls. Only one of them is open at a time, so panels no longer pile up; right-click a rail button and pick "Open in New Window" to keep a second panel open in its own window ("Put Back in the Left Panel" docks it again). The monitor moves right of the left panel; the right column is gone. Files, Export and History left the rail (still in the View menu, Export stays on the red button).
- Effects panel: an Effects | Stickers switch on top. Effects are in folders by kind (Text & Titles, Particles & Noise, Light & Glow, Color, Blur & Sharpen, Frame & Crop, Masks & Keying, Stylize & Distort, Motion & Time, Visualizers, Other, Audio), like the Premiere effects bin; search shows one flat list, and Enter adds the first match to the selected clip. Drag an effect onto a clip or double-click it. Stickers (emojis, sounds, text, transitions, graphics) are behind the switch.
- Project menu next to File: Home, New, Open, Save, Save As, Show Project Folder, Export Video, Close.
- Fixed (owner report): double-clicking a sound in Stickers could freeze the app ("not responding"). Sound previews now play through the system audio player instead of a second video-engine audio output, and the sound opens after the double-click is handled.
- Timeline polish after the owner reference: video clips are muted lavender with the clip name in white on the clip (no gray box, one name per clip), audio clips stay dark red with bright red waveforms, the sound under a video clip is a quieter centered waveform, and the selected clip has a 2 px red outline.
- Windows installer (DIST-001, owner request): `Pattistudio-<version>-Setup.exe`, a per-user install in `%LOCALAPPDATA%\Programs\Pattistudio` with no administrator prompt, Start menu entry, optional desktop icon, uninstaller, English and Turkish setup text. CI builds it on every run and tests install, update over an existing install (old program files removed), and that an existing project file is unchanged and still opens and renders.
- Automatic updates: the installed app checks the latest GitHub release 8 seconds after start (one request to api.github.com, no user data). A newer Setup.exe is downloaded in the background, checked against its SHA-256 file, and installed either right away ("Install now": the app closes, updates and opens again) or when the app is closed. Projects and settings live outside the program folder and are never changed by an update. Turn it off with the noupgrade setting or `--noupgrade`. Updates are looked up in the main repository and in a public releases-only repository (`patti-15/pattistudio-releases`), so the main repository can become private later without breaking updates. A portable (zip) copy only shows that a new version exists.
- Timeline rows are shorter by default (76 px instead of 128 px), so a video track and an audio track with its waveform fit on a laptop screen; Ctrl+= resets to this height, Ctrl++ / Ctrl+- change it.
- Audio clips in the timeline show their waveform Premiere-style: mirrored around a center line, bright red on the dark red clip (owner request).
- Graphics workspace tab (owner reference): the Editing layout with Stickers in front and the effect list filtered to text effects (titles, text).
- Home / Project Launcher (UI-006, owner reference): without a file to open, Patti'studio starts on a full-window Home screen: New Project and Open Project on the left, quick New Project shapes (16:9 YouTube, 9:16 Reels / Shorts, 1:1 Instagram, Custom), a banner, and Recent Projects with a thumbnail, folder, last change, duration and folder size, plus search and sort (Last Modified, Name, Size). New Project asks for name, location, aspect ratio (16:9, 9:16, 1:1, 4:5), resolution (720p to 4K) and frame rate. Thumbnails are made in the background when a project is saved. File > Home brings the screen back; "Go to the editor" closes it. No intro animation.
- Simple Export window (UI-007, owner request): the red Export button and File > Export > Video/Audio (Ctrl+M) open one plain window with a preview of the current frame, Name, Export to, Resolution (480p to 4K, keeps the project's aspect, so 9:16 stays vertical), Quality (Lower / Recommended / Higher), Codec (H.264, H.265, NVIDIA variants), Format (MP4, MOV), Frame rate and Export audio, with the duration, output size and an estimated file size at the bottom. Export starts the job directly; Advanced opens the full export panel.
- Properties panel (owner reference): folding Color (Brightness, Contrast, Saturation) and Audio (Volume in dB) sections under Transform for timeline clips; Audio also for audio-only clips. A value edits the clip's standard Brightness, Contrast, Saturation or Gain / Volume effect, added on the first change, so Effect Controls shows the same value and every change is one undo step. Both sections start folded and remember being opened.
- Fixed: dragging an effect from the effect list onto a timeline clip did nothing, because the effect's name was sent empty for most effects (found in the Windows UI test). The drag now carries the effect's id, so the dropped effect is added to that clip.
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
