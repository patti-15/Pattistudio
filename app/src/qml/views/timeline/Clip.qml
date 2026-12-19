/*
 * Copyright (c) 2013-2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
import QtQuick
import QtQuick.Controls
import Shotcut.Controls as Shotcut

Rectangle {
    id: clipRoot

    property string clipName: ''
    property string clipComment: ''
    property string clipResource: ''
    property string mltService: ''
    property int inPoint: 0
    property int outPoint: 0
    property int clipDuration: 0
    property int clipStart: 0
    // Prefix sum of durations. The delegate reads model.start until the first
    // layout stores it here, so a new clip does not paint at frame 0.
    property int laidOutStart: 0
    property bool hasLaidOutStart: false
    property bool isBlank: false
    property bool isAudio: false
    property bool isTransition: false
    property bool isAdjustment: false
    property bool isFiltered: false
    property string cutMarker: ''
    property int cutFrames: 0
    property string cutOut: ''
    property int fadeIn: 0
    property int fadeOut: 0
    property double gain: 0
    property bool adjustGainEnabled: true
    property int trackIndex
    property int originalTrackIndex: trackIndex
    // Patti'studio: -1 = drop on a new video track above the top track,
    // 1 = drop on a new audio track below the bottom track, 0 = normal move.
    property int newTrackDirection: 0
    property int originalClipIndex: index
    readonly property int readonlyClipIndex: index
    property int originalX: x
    property bool selected: false
    property string hash: ''
    property double speed: 1
    property string audioIndex: ''
    readonly property bool hasAudio: parseInt(audioIndex) > -1 || audioIndex === 'all'
    property int group: -1
    property bool isTrackMute: false
    // Pixel range from the model (start/duration * scale), not from item x/width.
    readonly property real clipPx: clipStart * multitrack.scaleFactor
    readonly property real clipPxW: clipDuration * multitrack.scaleFactor
    // Off-screen clips shrink to a 1px stub to avoid huge item allocations.
    // Narrow-but-visible clips must keep their real width (thin blue bars).
    readonly property bool offScreen: {
        if (Drag.active)
            return false;
        const pad = tracksFlickable.width;
        const viewLeft = tracksFlickable.contentX - pad;
        const viewRight = tracksFlickable.contentX + tracksFlickable.width + pad;
        const clipTop = trackRoot.y + y;
        const viewTop = tracksFlickable.contentY - pad;
        const viewBottom = tracksFlickable.contentY + tracksFlickable.height + pad;
        return (clipPx + clipPxW < viewLeft) || (clipPx > viewRight) || (clipTop + height < viewTop) || (clipTop > viewBottom);
    }
    property bool elided: offScreen || clipPxW < 15
    property bool thumbnailsLoaded: false
    readonly property int waveformMaxWidth: Math.max(application.maxTextureSize / 2, 2048)
    readonly property int waveformFirstTile: {
        if (elided || clipPxW <= 0)
            return 0;
        const localLeft = tracksFlickable.contentX - clipPx - tracksFlickable.width;
        return Math.max(0, Math.floor(localLeft / waveformMaxWidth));
    }
    readonly property int waveformTileCount: {
        if (elided || clipPxW <= 0 || isBlank || !settings.timelineShowWaveforms)
            return 0;
        if (!hasAudio)
            return 0;
        const localRight = tracksFlickable.contentX - clipPx + 2 * tracksFlickable.width;
        const last = Math.min(Math.ceil(clipPxW / waveformMaxWidth), Math.ceil(Math.max(localRight, 0) / waveformMaxWidth));
        return Math.min(8, Math.max(0, last - waveformFirstTile));
    }
    property color clipColor: isBlank ? 'transparent' : isTransition ? Qt.rgba(1, 1, 1, 0.14) : isAudio ? '#3a161c' : isAdjustment ? root.adjustmentClipColor : root.videoClipColor
    readonly property real _cornerRadius: settings.timelineRoundedCorners ? 6 : 0
    property real _roundLeft: {
        if (isBlank || !trackRoot || trackRoot.clipCount === 0)
            return 0;
        if (index === 0)
            return _cornerRadius;
        const prev = trackRoot.clipAt(index - 1);
        return (prev && prev.isBlank) ? _cornerRadius : 0;
    }
    property real _roundRight: {
        if (isBlank || !trackRoot)
            return 0;
        if (index === trackRoot.clipCount - 1)
            return _cornerRadius;
        const next = trackRoot ? trackRoot.clipAt(index + 1) : null;
        return (next && next.isBlank) ? _cornerRadius : 0;
    }
    readonly property real _leftRoundedInset: _roundLeft / 2
    readonly property real _rightRoundedInset: _roundRight / 2

    signal clicked(var clip, var mouse)
    signal clipRightClicked(var clip, var mouse)
    signal moved(var clip)
    signal dragged(var clip, var mouse)
    signal dropped(var clip)
    signal draggedToTrack(var clip, int direction)
    signal trimmingIn(var clip, real delta, var mouse)
    signal trimmedIn(var clip)
    signal trimmingOut(var clip, real delta, var mouse)
    signal trimmedOut(var clip)

    function updateSkim(mouseArea, mouse) {
        if (mouse.buttons === Qt.NoButton && mouse.modifiers === (Qt.ShiftModifier | Qt.AltModifier)) {
            const point = mouseArea.mapToItem(clipRoot, mouse.x, mouse.y);
            timeline.position = (clipRoot.x + point.x) / multitrack.scaleFactor;
            scrubMouseArea.skim = true;
            bubbleHelp.hide();
            return true;
        }
        return false;
    }

    function clearSkim() {
        scrubMouseArea.skim = false;
    }

    function reparent(track) {
        parent = track;
        isAudio = track.isAudio;
        height = track.height;
        generateWaveform(false);
    }

    function generateWaveform(force) {
        if (!waveform.visible && !force)
            return;
        for (let i = 0; i < waveformRepeater.count; i++)
            waveformRepeater.itemAt(i).update();
    }

    function updateThumbnails() {
        var s = inThumbnail.source.toString();
        if (s.substring(s.length - 1) !== '!') {
            inThumbnail.source = s + '!';
            resetThumbnailsSourceTimer.restart();
        }
        s = outThumbnail.source.toString();
        if (s.substring(s.length - 1) !== '!') {
            outThumbnail.source = s + '!';
            resetThumbnailsSourceTimer.restart();
        }
    }

    function imagePath(time) {
        if (isAudio || isBlank || isTransition || isAdjustment)
            return '';
        else
            return 'image://thumbnail/' + hash + '/' + mltService + '/' + clipResource + '#' + time;
    }

    // Match the timeline gain line to the clip gain filter's dB range.
    function gainLineY(gainValue) {
        const normalizedGain = Math.max(0, Math.min((gainValue + 70) / 80, 1));
        return clipRoot.height - waveform.height * normalizedGain;
    }

    // Keep timeline drag values aligned with the filter UI's 0.1 dB resolution.
    function quantizedGain(gainValue) {
        return Math.round(gainValue * 10) / 10;
    }

    function considerThumbnails() {
        if (!elided && !isBlank && !isAudio && !isTransition && !isAdjustment && settings.timelineShowThumbnails)
            thumbnailsLoaded = true;
    }

    // A radius of 0 must stay unset. Qt still uses the rounded-rectangle
    // border path when a corner radius property is set, and that path draws
    // the left and right edges thinner than a straight border at high DPI.
    function optionalCornerRadius(radius) {
        return radius > 0 ? radius : undefined;
    }

    topLeftRadius: optionalCornerRadius(_roundLeft)
    bottomLeftRadius: optionalCornerRadius(_roundLeft)
    topRightRadius: optionalCornerRadius(_roundRight)
    bottomRightRadius: optionalCornerRadius(_roundRight)
    onElidedChanged: considerThumbnails()
    Component.onCompleted: considerThumbnails()

    Connections {
        target: settings
        function onTimelineShowThumbnailsChanged() {
            considerThumbnails();
        }
    }

    border.color: (selected || Drag.active || trackIndex != originalTrackIndex) ? group < 0 ? application.playheadColor : 'white' : isTransition ? '#ccffffff' : Qt.darker(clipColor, 1.6)
    border.width: (isBlank && !selected) ? 0 : (selected && !isBlank) ? 2 : 1
    clip: !offScreen && clipPxW < 4096
    color: clipColor
    gradient: offScreen ? null : clipGradient
    width: offScreen ? 1 : clipPxW
    Drag.active: mouseArea.drag.active
    Drag.proposedAction: Qt.MoveAction
    opacity: Drag.active ? 0.5 : 1

    Binding on x {
        value: clipRoot.clipPx
        when: !clipRoot.Drag.active
    }
    states: [
        State {
            name: 'normal'
            when: !clipRoot.selected

            PropertyChanges {
                target: clipRoot
                z: 0
            }
        },
        State {
            name: 'selectedBlank'
            when: clipRoot.selected && clipRoot.isBlank

            PropertyChanges {
                target: gradientStop2
                color: Qt.lighter(selectedTrackColor)
            }

            PropertyChanges {
                target: gradientStop
                color: Qt.darker(selectedTrackColor)
            }
        },
        State {
            name: 'selected'
            when: clipRoot.selected

            PropertyChanges {
                target: clipRoot
                z: 1
            }

            PropertyChanges {
                target: gradientStop
                color: Qt.darker(clipColor)
            }
        }
    ]

    MouseArea {
        id: clipNameHover

        anchors.fill: parent
        enabled: !isBlank && !mouseArea.drag.active && !trimInMouseArea.drag.active && !trimOutMouseArea.drag.active && !fadeInMouseArea.drag.active && !fadeOutMouseArea.drag.active
        propagateComposedEvents: true
        acceptedButtons: Qt.NoButton
        hoverEnabled: true
        onEntered: {
            nameHoverTimer.start();
        }
        onPositionChanged: mouse => {
            if (clipRoot.updateSkim(clipNameHover, mouse)) {
                nameHoverTimer.stop();
                return;
            }
            clipRoot.clearSkim();
            bubbleHelp.hide();
            nameHoverTimer.restart();
        }
        onExited: {
            clipRoot.clearSkim();
            nameHoverTimer.stop();
            bubbleHelp.hide();
        }

        Timer {
            id: nameHoverTimer

            interval: 1000
            onTriggered: {
                // Limit text to 200 pixels
                var text = fontMetrics.elidedText(clipName.trim(), Qt.ElideRight, 200);
                if (text.length > 0) {
                    var commentLines = clipComment.split('\n');
                    if (commentLines.length > 0) {
                        var comment = fontMetrics.elidedText(commentLines[0].trim(), Qt.ElideRight, 200);
                        if (comment.length > 0)
                            text += '<br>' + comment;
                    }
                    text += '<br>' + application.timeFromFrames(clipDuration);
                    bubbleHelp.show(text);
                }
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: isBlank
        acceptedButtons: Qt.RightButton
        onClicked: {
            timeline.position = timeline.position; // pause
            clipRoot.clicked(clipRoot, mouse);
            clipRoot.clipRightClicked(clipRoot, mouse);
        }
    }

    // Patti'studio Razor Tool (C): click a clip to cut it at the mouse position.
    MouseArea {
        id: razorArea

        anchors.fill: parent
        z: 100
        enabled: timeline.razorTool && !isBlank && !isTransition
        visible: enabled
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.SplitHCursor
        // Patti'studio: the cut snaps to clip edges on other tracks, markers
        // and the playhead when it is close (hold Alt to cut freely).
        property real cutX: snapped(mouseX, false)
        function snapped(x, alt) {
            if (alt)
                return x;
            return root.magnetPoint(clipRoot.x + x, clipRoot) - clipRoot.x;
        }
        onClicked: mouse => {
            const x = snapped(mouse.x, mouse.modifiers & Qt.AltModifier);
            if (x > 0 && x < clipRoot.width)
                timeline.split(trackIndex, index, Math.round((clipRoot.x + x) / multitrack.scaleFactor));
        }

        Rectangle {
            // cut line preview
            visible: razorArea.containsMouse
            x: razorArea.cutX
            width: razorArea.cutX !== razorArea.mouseX ? 2 : 1
            height: parent.height
            color: razorArea.cutX !== razorArea.mouseX ? '#ffd23d' : 'white'
        }
    }

    // Patti'studio Slip Tool (Y): drag a clip to change which part of the
    // source it shows; it keeps its place and length. Dragging right shows
    // earlier source frames (as in Premiere).
    MouseArea {
        id: slipArea

        property real startX: 0
        property int slipFrames: 0

        anchors.fill: parent
        z: 100
        enabled: timeline.slipTool && !isBlank && !isTransition
        visible: enabled
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.SizeHorCursor
        onPressed: mouse => {
            startX = mouse.x;
            slipFrames = 0;
        }
        onPositionChanged: mouse => {
            if (pressed)
                slipFrames = Math.round((startX - mouse.x) / multitrack.scaleFactor);
        }
        onReleased: {
            if (slipFrames !== 0)
                timeline.slipClip(trackIndex, index, slipFrames);
            slipFrames = 0;
        }

        Rectangle {
            visible: slipArea.pressed && slipArea.slipFrames !== 0
            anchors.centerIn: parent
            width: slipLabel.implicitWidth + 12
            height: slipLabel.implicitHeight + 6
            radius: 3
            color: '#cc000000'

            Text {
                id: slipLabel

                anchors.centerIn: parent
                color: 'white'
                text: qsTr('In %1').arg(application.timeFromFrames(Math.max(0, inPoint + slipArea.slipFrames)))
            }
        }
    }

    // Patti'studio: badge while a drag will put the clip on a new track.
    Rectangle {
        visible: clipRoot.newTrackDirection !== 0 && mouseArea.pressed
        z: 101
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: clipRoot.newTrackDirection < 0 ? parent.top : undefined
        anchors.bottom: clipRoot.newTrackDirection > 0 ? parent.bottom : undefined
        anchors.margins: 4
        width: newTrackLabel.implicitWidth + 14
        height: newTrackLabel.implicitHeight + 8
        radius: 4
        color: application.playheadColor
        border.color: 'white'

        Text {
            id: newTrackLabel

            anchors.centerIn: parent
            color: 'white'
            font.bold: true
            text: clipRoot.newTrackDirection < 0 ? qsTr('\u2191 New video track') : qsTr('\u2193 New audio track')
        }
    }

    // Patti'studio Slide Tool (U): drag a clip along the track; the clips
    // before and after it get longer / shorter so nothing else moves.
    MouseArea {
        id: slideArea

        property real startX: 0
        property int slideFrames: 0

        anchors.fill: parent
        z: 100
        enabled: timeline.slideTool && !isBlank && !isTransition
        visible: enabled
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.SizeHorCursor
        onPressed: mouse => {
            startX = mouse.x;
            slideFrames = 0;
        }
        onPositionChanged: mouse => {
            if (pressed)
                slideFrames = timeline.slideClamp(trackIndex, index, Math.round((mouse.x - startX) / multitrack.scaleFactor));
        }
        onReleased: {
            if (slideFrames !== 0)
                timeline.slideClip(trackIndex, index, slideFrames);
            else if (Math.abs(mouseX - startX) > 2)
                timeline.slideClip(trackIndex, index, Math.round((mouseX - startX) / multitrack.scaleFactor));
            slideFrames = 0;
        }

        Rectangle {
            // preview of the new clip position
            visible: slideArea.pressed && slideArea.slideFrames !== 0
            x: slideArea.slideFrames * multitrack.scaleFactor
            width: parent.width
            height: parent.height
            color: 'transparent'
            border.color: 'white'
            border.width: 2
        }

        Rectangle {
            visible: slideArea.pressed && slideArea.slideFrames !== 0
            anchors.centerIn: parent
            width: slideLabel.implicitWidth + 12
            height: slideLabel.implicitHeight + 6
            radius: 3
            color: '#cc000000'

            Text {
                id: slideLabel

                anchors.centerIn: parent
                color: 'white'
                text: (slideArea.slideFrames > 0 ? '+' : '-') + application.timeFromFrames(Math.abs(slideArea.slideFrames))
            }
        }
    }

    // Patti'studio Track Select Forward Tool: click selects this clip and
    // everything after it (all tracks); Shift+click keeps to this track.
    MouseArea {
        anchors.fill: parent
        z: 100
        enabled: timeline.trackSelectTool && !isTransition
        visible: enabled
        acceptedButtons: Qt.LeftButton
        cursorShape: Qt.SizeHorCursor
        onClicked: mouse => {
            timeline.selectForward(trackIndex, clipStart, !(mouse.modifiers & Qt.ShiftModifier));
        }
    }

    MouseArea {
        id: mouseArea

        property int startX
        // drag.active is cleared before onReleased; remember that a real drag happened.
        property bool dragActivated: false

        anchors.fill: parent
        enabled: !isBlank
        acceptedButtons: Qt.LeftButton
        drag.target: parent
        drag.axis: Drag.XAxis
        onPressed: mouse => {
            if (!doubleClickTimer.running) {
                doubleClickTimer.restart();
                doubleClickTimer.isFirstRelease = true;
            }
            root.stopScrolling = true;
            originalX = parent.x;
            originalTrackIndex = trackIndex;
            originalClipIndex = index;
            startX = parent.x;
            dragActivated = false;
            clipRoot.forceActiveFocus();
            clipRoot.clicked(clipRoot, mouse);
        }
        onPositionChanged: mouse => {
            // Handle vertical drag (track change) regardless of horizontal drag.active,
            // since drag.axis is XAxis and purely vertical moves never activate drag.
            if (mouse.y < 0 && trackIndex > 0) {
                dragActivated = true;
                clipRoot.newTrackDirection = 0;
                parent.draggedToTrack(clipRoot, -1);
            } else if (mouse.y > height && (trackIndex + 1) < root.trackCount) {
                dragActivated = true;
                clipRoot.newTrackDirection = 0;
                parent.draggedToTrack(clipRoot, 1);
            } else if (mouse.y < -6 && trackIndex === 0 && !isAudio) {
                // Any drag above the top video track (even onto the ruler) asks
                // for a new track; tall tracks made a half-height limit unreachable.
                // Dragged above the top video track: offer a new track (Premiere-like).
                if (clipRoot.newTrackDirection !== -1)
                    application.showStatusMessage(qsTr('Release to put the clip on a new video track'), 3);
                dragActivated = true;
                clipRoot.newTrackDirection = -1;
            } else if (mouse.y > height + 6 && (trackIndex + 1) === root.trackCount && isAudio) {
                if (clipRoot.newTrackDirection !== 1)
                    application.showStatusMessage(qsTr('Release to put the clip on a new audio track'), 3);
                dragActivated = true;
                clipRoot.newTrackDirection = 1;
            } else if (mouse.y >= 0 && mouse.y <= height) {
                clipRoot.newTrackDirection = 0;
            }
            // Ignore horizontal movement below the drag threshold. Otherwise magnet
            // snap can nudge clip.x during a click-to-select, and at default zoom a
            // sub-pixel nudge is already 1–2 frames — committing that creates a tiny
            // transition.
            if (!drag.active)
                return;
            dragActivated = true;
            parent.dragged(clipRoot, mouse);
        }
        onReleased: mouse => {
            root.stopScrolling = false;
            if (!doubleClickTimer.isFirstRelease && doubleClickTimer.running) {
                // double click
                timeline.position = Math.round(clipRoot.x / multitrack.scaleFactor);
                doubleClickTimer.stop();
            } else {
                // single click
                doubleClickTimer.isFirstRelease = false;
                parent.y = 0;
                var delta = parent.x - startX;
                // At low zoom, magnet snap may move by <1px while changing the
                // frame. Commit when the frame changes, not only when abs(delta)>=1.
                // Require a real drag so click-to-select cannot commit a frame nudge.
                var startFrame = Math.round(startX / multitrack.scaleFactor);
                var frame = Math.round(parent.x / multitrack.scaleFactor);
                if (trackIndex !== originalTrackIndex || clipRoot.newTrackDirection !== 0 || (dragActivated && (Math.abs(delta) >= 1 || frame !== startFrame))) {
                    parent.moved(clipRoot);
                    originalX = parent.x;
                    originalTrackIndex = trackIndex;
                } else if (mouse.modifiers === Qt.NoModifier) {
                    parent.dropped(clipRoot);
                    clipRoot.clicked(clipRoot, mouse);
                }
            }
        }

        Timer {
            id: doubleClickTimer

            property bool isFirstRelease

            interval: 500 //ms
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.RightButton
            propagateComposedEvents: true
            cursorShape: (trimInMouseArea.drag.active || trimOutMouseArea.drag.active) ? Qt.SizeHorCursor : (fadeInMouseArea.drag.active || fadeOutMouseArea.drag.active) ? Qt.PointingHandCursor : mouseArea.drag.active ? Qt.ClosedHandCursor : isBlank ? Qt.ArrowCursor : Qt.OpenHandCursor
            onClicked: mouse => {
                timeline.position = timeline.position; // pause
                clipRoot.forceActiveFocus();
                clipRoot.clicked(clipRoot, mouse);
                clipRoot.clipRightClicked(clipRoot, mouse);
            }
        }
    }

    Image {
        id: outThumbnail

        visible: !elided && !isBlank && !isAdjustment && settings.timelineShowThumbnails && parent.height > 20 && x > inThumbnail.width
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: parent.border.width
        anchors.rightMargin: parent.border.width + _rightRoundedInset
        anchors.bottom: parent.bottom
        anchors.bottomMargin: parent.height / 2
        width: height * 16 / 9
        fillMode: Image.PreserveAspectFit
        source: clipRoot.thumbnailsLoaded ? imagePath(outPoint) : ''
    }

    Image {
        id: inThumbnail

        visible: !elided && !isBlank && !isAdjustment && settings.timelineShowThumbnails && parent.height > 20
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: parent.border.width
        anchors.leftMargin: parent.border.width + _leftRoundedInset
        anchors.rightMargin: parent.border.width
        anchors.bottom: parent.bottom
        anchors.bottomMargin: parent.height / 2
        width: height * 16 / 9
        fillMode: Image.PreserveAspectFit
        source: clipRoot.thumbnailsLoaded ? imagePath(inPoint) : ''
    }

    Loader {
        anchors.fill: parent
        active: !elided && isTransition
        sourceComponent: transitionComponent
    }

    Component {
        id: transitionComponent

        Shotcut.TimelineTransition {
            property var color: isAudio ? '#6e6e78' : root.shotcutBlue

            anchors.fill: parent
            anchors.margins: selected ? parent.border.width : 0
            // Patti'studio: a see-through box over where the two clips meet.
            opacity: 0.35
            colorA: color
            colorB: clipRoot.selected ? Qt.darker(color) : Qt.lighter(color)
        }
    }

    Item {
        id: waveform

        readonly property real leftOffset: Math.max(_leftRoundedInset, parent.border.width)
        readonly property real rightOffset: Math.max(_rightRoundedInset, parent.border.width)
        readonly property real availableWidth: Math.max(0, clipRoot.width - leftOffset - rightOffset)

        visible: !elided && !isBlank && settings.timelineShowWaveforms && hasAudio
        height: (isAudio || parent.height <= 20) ? parent.height - (_cornerRadius / 2) : parent.height * 0.4
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: leftOffset
        anchors.rightMargin: rightOffset
        anchors.bottomMargin: parent.border.width
        opacity: isTrackMute ? 0.2 : isAudio ? 0.95 : 0.55

        Repeater {
            id: waveformRepeater

            model: clipRoot.waveformTileCount

            Shotcut.TimelineWaveform {
                property int channels: 2
                property int tileIndex: clipRoot.waveformFirstTile + index

                trackIndex: clipRoot.trackIndex
                clipIndex: clipRoot.readonlyClipIndex
                x: tileIndex * waveformMaxWidth
                width: Math.min(waveformMaxWidth, waveform.availableWidth - x)
                height: waveform.height
                // Patti'studio (owner reference): clearly visible waveforms, red on audio.
                fillColor: isAudio ? '#ff4d63' : Qt.lighter(clipColor, 1.7)
                centered: true
                inPoint: Math.round((clipRoot.inPoint + tileIndex * waveformMaxWidth / timeScale) * speed) * channels
                outPoint: inPoint + Math.round(width / timeScale * speed) * channels
                active: ((clipRoot.x + x + width) > tracksFlickable.contentX) && ((clipRoot.x + x) < tracksFlickable.contentX + tracksFlickable.width) && ((trackRoot.y + y + height) > tracksFlickable.contentY) && ((trackRoot.y + y) < tracksFlickable.contentY + tracksFlickable.height)

                Component.onCompleted: connectToModel()
            }
        }
    }

    Rectangle {
        id: audioPeakLine

        width: parent.width - parent.border.width * 2
        visible: waveform.visible && !isTransition && parent.height > 35
        height: audioPeakMouseArea.dragging ? 2 : 1
        anchors.left: parent.left
        anchors.leftMargin: parent.border.width
        y: clipRoot.gainLineY(gain)
        color: audioPeakMouseArea.enabled ? audioPeakMouseArea.dragging ? Qt.lighter(parent.color) : Qt.darker(clipColor) : 'gray'
        opacity: waveform.opacity

        MouseArea {
            id: audioPeakMouseArea

            property bool dragging: false
            property real lastMappedY: 0

            enabled: adjustGainEnabled && settings.timelineAdjustGain
            hoverEnabled: true
            anchors.fill: parent
            anchors.topMargin: -2
            anchors.bottomMargin: -2
            cursorShape: enabled ? Qt.SizeVerCursor : mouseArea.cursorShape
            onPressed: mouse => {
                if (!(mouse.modifiers & Qt.ControlModifier) || !(mouse.modifiers & Qt.AltModifier)) {
                    mouse.accepted = false;
                    return;
                }
                root.stopScrolling = true;
                dragging = true;
                lastMappedY = mapToItem(clipRoot, mouse.x, mouse.y).y;
                parent.y = parent.y; // break binding for manual positioning
            }
            onReleased: {
                root.stopScrolling = false;
                dragging = false;
                parent.y = Qt.binding(() => clipRoot.gainLineY(clipRoot.gain));
            }
            onPositionChanged: mouse => {
                if (clipRoot.updateSkim(audioPeakMouseArea, mouse))
                    return;
                clipRoot.clearSkim();
                if (!dragging)
                    return;
                let currentY = mapToItem(clipRoot, mouse.x, mouse.y).y;
                let delta = currentY - lastMappedY;
                lastMappedY = currentY;
                let newY = Math.max(clipRoot.height - waveform.height, Math.min(clipRoot.height, parent.y + delta));
                parent.y = newY;
                let relY = newY - (clipRoot.height - waveform.height);
                let value = (waveform.height - Math.max(0, Math.min(relY, waveform.height))) / waveform.height;
                let gainVal = clipRoot.quantizedGain(-80 /* dB */ * (1 - value) + 10);
                if (!timeline.changeGain(trackIndex, index, gainVal))
                    parent.y = Qt.binding(() => clipRoot.gainLineY(clipRoot.gain));
            }
            onExited: clipRoot.clearSkim()
            onDoubleClicked: timeline.changeGain(trackIndex, index, 0)

            ToolTip {
                visible: adjustGainEnabled && (parent.containsMouse || parent.dragging)
                text: clipRoot.quantizedGain(clipRoot.gain).toFixed(1) + ' dB' + (parent.dragging ? '' : "\n" + qsTr('Hold %1 to adjust\n%1 double-click to reset').arg(application.OS === 'macOS' ? '⌥⌘' : 'Ctrl+Alt'))
                delay: parent.pressed ? 0 : 500
                timeout: parent.pressed ? -1 : 5000
                onVisibleChanged: {
                    if (visible) {
                        const mouse = application.mousePos;
                        // QQuickItem.mapFromGlobal() ignores the QQuickWidget offset in Qt 6.12, but mapToGlobal() does not.
                        const origin = parent.mapToGlobal(0, 0);
                        x = mouse.x - origin.x + 20;
                        y = Math.max(mouse.y - origin.y - 20, 0);
                    }
                }
            }
        }
    }

    Rectangle {
        id: leftLabelBackground

        // Patti'studio (owner reference): name on the clip body, no box.
        color: 'transparent'
        visible: !elided && !isBlank && !isTransition
        opacity: 0.7
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.topMargin: parent.border.width
        anchors.leftMargin: parent.border.width + _leftRoundedInset + ((isAudio || isAdjustment || !settings.timelineShowThumbnails) ? filtersIcon.enabledWidth : (inThumbnail.width + filtersIcon.width))
        width: label.width + 2
        height: label.height
    }

    Text {
        id: label

        text: clipName
        visible: !elided && !isBlank && !isTransition
        width: Math.min(implicitWidth, parent.width - leftLabelBackground.anchors.leftMargin - _rightRoundedInset - 2 * parent.border.width)
        font.pointSize: 8
        color: 'white'
        style: Text.Raised
        styleColor: '#99000000'

        anchors {
            top: parent.top
            left: leftLabelBackground.left
            margins: parent.border.width
        }
    }

    Rectangle {
        id: rightLabelBackground

        color: 'lightgray'
        visible: labelRight.visible
        opacity: 0.7
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: parent.border.width
        anchors.rightMargin: parent.border.width + _rightRoundedInset + ((isAudio || isAdjustment || !settings.timelineShowThumbnails) ? 0 : outThumbnail.width)
        width: labelRight.width + 2
        height: labelRight.height
    }

    Text {
        id: labelRight

        text: clipName
        // Patti'studio (owner reference): one name per clip, on the left.
        visible: false
        font.pointSize: 8
        color: 'white'

        anchors {
            top: parent.top
            right: rightLabelBackground.right
            topMargin: parent.border.width + 1
            rightMargin: parent.border.width
        }
    }

    ToolButton {
        id: filtersIcon

        property real enabledWidth: enabled ? 2 * width : width

        visible: !elided && !isBlank && isFiltered
        icon.source: 'qrc:///icons/light/32x32/view-filter.png'
        icon.width: 16
        icon.height: 16
        opacity: 0.7
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.topMargin: parent.border.width
        anchors.leftMargin: parent.border.width + _leftRoundedInset + ((isAudio || isAdjustment || !settings.timelineShowThumbnails) ? (enabled ? width : 0) : inThumbnail.width)
        width: visible ? label.height : 0
        height: label.height
        padding: 0
        focusPolicy: Qt.NoFocus
        ToolTip.visible: hovered
        ToolTip.text: qsTr('Edit clip effects')
        z: 5
        onClicked: timeline.editClipEffects(clipRoot.trackIndex, clipRoot.readonlyClipIndex)
        background: Rectangle {
            implicitWidth: 16
            implicitHeight: 16
            color: 'lightgray'
            opacity: 1
        }
    }

    // Patti'studio: a cut transition is one see-through box centred on the
    // cut, over the end of the outgoing clip and the start of the incoming
    // one. Each clip draws its half (clips clip their children), so the two
    // halves meet exactly on the cut. Click either half to edit or remove.
    component CutHalf: Rectangle {
        id: half
        property bool incoming: true
        property int frames: 0
        property string cutId: ''
        property real pxPerFrame: 1
        property int trackIdx: 0
        property int rightClip: 0
        width: Math.max(6, frames * pxPerFrame)
        height: parent.height - 6
        y: 3
        color: halfMouse.containsMouse ? '#55ffffff' : '#33ffffff'
        border.color: '#ccffffff'
        border.width: 1
        radius: 3
        z: 6
        // Square off the side that touches the cut.
        Rectangle {
            width: half.radius + 1
            height: parent.height
            x: half.incoming ? 0 : parent.width - width
            color: 'transparent'
            Rectangle { width: parent.width; height: 1; y: 0; color: half.border.color }
            Rectangle { width: parent.width; height: 1; y: parent.height - 1; color: half.border.color }
        }
        // Dashed line on the cut itself.
        Column {
            x: half.incoming ? 0 : parent.width - 1
            spacing: 3
            Repeater {
                model: Math.floor(half.height / 7)
                Rectangle { width: 1; height: 4; color: 'white' }
            }
        }
        Text {
            visible: half.width > 30 && half.height > 18
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: half.incoming ? parent.left : undefined
            anchors.right: half.incoming ? undefined : parent.right
            anchors.leftMargin: 5
            anchors.rightMargin: 5
            text: '⋈'
            color: 'white'
            font.pixelSize: 13
            style: Text.Outline
            styleColor: '#80000000'
        }
        MouseArea {
            id: halfMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            ToolTip.visible: containsMouse
            ToolTip.text: qsTr('Transition: click to change its speed or remove it')
            onClicked: timeline.editCutMarker(half.trackIdx, half.rightClip, half.cutId)
        }
    }

    Loader {
        active: clipRoot.cutMarker !== '' && !clipRoot.elided
        x: 0
        height: parent.height
        z: 6
        sourceComponent: CutHalf {
            incoming: true
            pxPerFrame: timeScale
            trackIdx: clipRoot.trackIndex
            rightClip: clipRoot.readonlyClipIndex
            frames: clipRoot.cutFrames
            cutId: clipRoot.cutMarker
        }
    }

    Loader {
        active: clipRoot.cutOut !== '' && !clipRoot.elided
        anchors.right: parent.right
        height: parent.height
        z: 6
        sourceComponent: CutHalf {
            incoming: false
            pxPerFrame: timeScale
            trackIdx: clipRoot.trackIndex
            rightClip: clipRoot.readonlyClipIndex + 1
            frames: parseInt(clipRoot.cutOut.split('|')[1] || '0')
            cutId: clipRoot.cutOut.split('|')[0]
        }
    }

    // Patti'studio: edit the score history without splitting the clip.
    Loader {
        active: clipRoot.clipName === 'Scoreboard' && clipRoot.height >= 24
        visible: active && clipRoot.width > width + 24
        anchors.centerIn: parent
        z: 5
        sourceComponent: Row {
            spacing: 2
            ToolButton {
                text: 'L +1'
                height: 22
                onClicked: timeline.scoreAtPlayhead(clipRoot.trackIndex, clipRoot.readonlyClipIndex, false)
                ToolTip.visible: hovered
                ToolTip.text: qsTr('Left +1 from the playhead. No split needed.')
            }
            ToolButton {
                text: qsTr('Edit')
                height: 22
                onClicked: timeline.editStatCard(clipRoot.trackIndex, clipRoot.readonlyClipIndex)
            }
            ToolButton {
                text: 'R +1'
                height: 22
                onClicked: timeline.scoreAtPlayhead(clipRoot.trackIndex, clipRoot.readonlyClipIndex, true)
                ToolTip.visible: hovered
                ToolTip.text: qsTr('Right +1 from the playhead. No split needed.')
            }
        }
    }

    Shotcut.TimelineTriangle {
        id: fadeInTriangle

        visible: !elided && !isBlank && !isTransition
        width: parent.fadeIn * timeScale
        height: parent.height - parent.border.width * 2
        cornerRadius: _roundLeft
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.leftMargin: parent.border.width
        anchors.topMargin: parent.border.width
        opacity: 0.5
    }

    Rectangle {
        id: fadeInControl

        enabled: !elided && !isBlank && !isTransition
        anchors.left: fadeInTriangle.right
        anchors.top: fadeInTriangle.top
        anchors.leftMargin: Math.min(clipRoot.width - fadeInTriangle.width - width, 0)
        anchors.topMargin: -3
        width: 14
        height: 14
        radius: 7
        z: 1
        color: 'black'
        border.width: 2
        border.color: 'white'
        opacity: 0
        Drag.active: fadeInMouseArea.drag.active

        MouseArea {
            // trackRoot.clipSelected(clipRoot, trackRoot) TODO
            id: fadeInMouseArea

            property int startX
            property int startFadeIn

            anchors.fill: parent
            hoverEnabled: parent.enabled
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            drag.target: parent
            drag.axis: Drag.XAxis
            drag.minimumX: 0
            drag.maximumX: clipRoot.width
            onEntered: parent.opacity = 0.7
            onExited: {
                clipRoot.clearSkim();
                parent.opacity = 0;
            }
            onPressed: {
                root.stopScrolling = true;
                startX = parent.x;
                startFadeIn = fadeIn;
                parent.anchors.left = undefined;
                parent.opacity = 1;
            }
            onReleased: {
                root.stopScrolling = false;
                parent.anchors.left = fadeInTriangle.right;
                bubbleHelp.hide();
            }
            onPositionChanged: mouse => {
                if (clipRoot.updateSkim(fadeInMouseArea, mouse))
                    return;
                clipRoot.clearSkim();
                if (mouse.buttons === Qt.LeftButton) {
                    var delta = Math.round((parent.x - startX) / timeScale);
                    var duration = Math.min(Math.max(0, startFadeIn + delta), clipDuration);
                    timeline.fadeIn(trackIndex, index, duration);
                    // Show fade duration as time in a "bubble" help.
                    var s = application.timeFromFrames(duration);
                    bubbleHelp.show(s.substring(6));
                }
            }
            onDoubleClicked: timeline.fadeIn(trackIndex, index, (fadeIn > 0) ? 0 : Math.round(profile.fps))
        }

        SequentialAnimation on scale {
            loops: Animation.Infinite
            running: fadeInMouseArea.containsMouse

            NumberAnimation {
                from: 1
                to: 1.5
                duration: 250
                easing.type: Easing.InOutQuad
            }

            NumberAnimation {
                from: 1.5
                to: 1
                duration: 250
                easing.type: Easing.InOutQuad
            }
        }
    }

    Shotcut.TimelineTriangle {
        id: fadeOutTriangle

        visible: !elided && !isBlank && !isTransition
        width: parent.fadeOut * timeScale
        height: parent.height - parent.border.width * 2
        cornerRadius: _roundRight
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: parent.border.width
        anchors.topMargin: parent.border.width
        opacity: 0.5

        transform: Scale {
            xScale: -1
            origin.x: fadeOutTriangle.width / 2
        }
    }

    Rectangle {
        id: fadeOutControl

        enabled: !elided && !isBlank && !isTransition
        anchors.right: fadeOutTriangle.left
        anchors.top: fadeOutTriangle.top
        anchors.rightMargin: Math.min(clipRoot.width - fadeOutTriangle.width - width, 0)
        anchors.topMargin: -3
        width: 14
        height: 14
        radius: 7
        color: 'black'
        border.width: 2
        border.color: 'white'
        opacity: 0
        Drag.active: fadeOutMouseArea.drag.active

        MouseArea {
            id: fadeOutMouseArea

            property int startX
            property int startFadeOut

            anchors.fill: parent
            hoverEnabled: parent.enabled
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            drag.target: parent
            drag.axis: Drag.XAxis
            drag.minimumX: -width - 1
            drag.maximumX: clipRoot.width
            onEntered: parent.opacity = 0.7
            onExited: {
                clipRoot.clearSkim();
                parent.opacity = 0;
            }
            onPressed: {
                root.stopScrolling = true;
                startX = parent.x;
                startFadeOut = fadeOut;
                parent.anchors.right = undefined;
                parent.opacity = 1;
            }
            onReleased: {
                root.stopScrolling = false;
                parent.anchors.right = fadeOutTriangle.left;
                bubbleHelp.hide();
            }
            onPositionChanged: mouse => {
                if (clipRoot.updateSkim(fadeOutMouseArea, mouse))
                    return;
                clipRoot.clearSkim();
                if (mouse.buttons === Qt.LeftButton) {
                    var delta = Math.round((startX - parent.x) / timeScale);
                    var duration = Math.min(Math.max(0, startFadeOut + delta), clipDuration);
                    timeline.fadeOut(trackIndex, index, duration);
                    // Show fade duration as time in a "bubble" help.
                    var s = application.timeFromFrames(duration);
                    bubbleHelp.show(s.substring(6));
                }
            }
            onDoubleClicked: timeline.fadeOut(trackIndex, index, (fadeOut > 0) ? 0 : Math.round(profile.fps))
        }

        SequentialAnimation on scale {
            loops: Animation.Infinite
            running: fadeOutMouseArea.containsMouse

            NumberAnimation {
                from: 1
                to: 1.5
                duration: 250
                easing.type: Easing.InOutQuad
            }

            NumberAnimation {
                from: 1.5
                to: 1
                duration: 250
                easing.type: Easing.InOutQuad
            }
        }
    }

    Rectangle {
        id: trimIn

        enabled: trimInMouseArea.drag.active || (!elided && !isBlank)
        anchors.left: parent.left
        anchors.leftMargin: 0
        height: parent.height
        width: 5
        color: isAudio ? 'green' : 'lawngreen'
        opacity: 0
        Drag.active: trimInMouseArea.drag.active
        Drag.proposedAction: Qt.MoveAction

        MouseArea {
            id: trimInMouseArea

            property double startX

            anchors.fill: parent
            hoverEnabled: parent.enabled
            cursorShape: enabled ? Qt.SizeHorCursor : Qt.ArrowCursor
            drag.target: parent
            drag.axis: Drag.XAxis
            onPressed: {
                root.stopScrolling = true;
                startX = mapToItem(null, x, y).x;
                originalX = 0; // reusing originalX to accumulate delta for bubble help
                parent.anchors.left = undefined;
                originalClipIndex = index;
            }
            onReleased: {
                root.stopScrolling = false;
                parent.anchors.left = clipRoot.left;
                clipRoot.trimmedIn(clipRoot);
                parent.opacity = 0;
            }
            onPositionChanged: mouse => {
                if (clipRoot.updateSkim(trimInMouseArea, mouse))
                    return;
                clipRoot.clearSkim();
                if (mouse.buttons === Qt.LeftButton) {
                    var newX = mapToItem(null, x, y).x;
                    var delta = Math.round((newX - startX) / timeScale);
                    if (Math.abs(delta) > 0) {
                        originalX += delta;
                        clipRoot.trimmingIn(clipRoot, delta, mouse);
                        startX = newX;
                    }
                }
            }
            onEntered: parent.opacity = 0.5
            onExited: {
                clipRoot.clearSkim();
                parent.opacity = 0;
            }
        }
    }

    Rectangle {
        id: trimOut

        enabled: trimOutMouseArea.drag.active || (!elided && !isBlank)
        anchors.right: parent.right
        anchors.rightMargin: 0
        height: parent.height
        width: 5
        color: 'red'
        opacity: 0
        Drag.active: trimOutMouseArea.drag.active
        Drag.proposedAction: Qt.MoveAction

        MouseArea {
            id: trimOutMouseArea

            property int duration

            anchors.fill: parent
            hoverEnabled: parent.enabled
            cursorShape: enabled ? Qt.SizeHorCursor : Qt.ArrowCursor
            drag.target: parent
            drag.axis: Drag.XAxis
            onPressed: {
                root.stopScrolling = true;
                duration = clipDuration;
                originalX = 0; // reusing originalX to accumulate delta for bubble help
                parent.anchors.right = undefined;
            }
            onReleased: {
                root.stopScrolling = false;
                parent.anchors.right = clipRoot.right;
                clipRoot.trimmedOut(clipRoot);
            }
            onPositionChanged: mouse => {
                if (clipRoot.updateSkim(trimOutMouseArea, mouse))
                    return;
                clipRoot.clearSkim();
                if (mouse.buttons === Qt.LeftButton) {
                    var newDuration = Math.round((parent.x + parent.width) / timeScale);
                    var delta = duration - newDuration;
                    if (Math.abs(delta) > 0) {
                        originalX += delta;
                        clipRoot.trimmingOut(clipRoot, delta, mouse);
                        duration = newDuration;
                    }
                }
            }
            onEntered: parent.opacity = 0.5
            onExited: {
                clipRoot.clearSkim();
                parent.opacity = 0;
            }
        }
    }

    Timer {
        id: resetThumbnailsSourceTimer

        interval: 5000
        onTriggered: {
            var s = inThumbnail.source.toString();
            if (s.substring(s.length - 1) === '!')
                inThumbnail.source = s.substring(0, s.length - 1);
            s = inThumbnail.source.toString();
            if (s.substring(s.length - 1) === '!')
                inThumbnail.source = s.substring(0, s.length - 1);
        }
    }

    Gradient {
        id: clipGradient

        GradientStop {
            id: gradientStop

            position: 0
            color: Qt.lighter(clipColor, 1.25) // Patti'studio: flatter clip look
        }

        GradientStop {
            id: gradientStop2

            position: 1
            color: clipColor
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: settings.timelineRoundedCorners
        color: 'transparent'
        border.color: clipRoot.border.color
        border.width: clipRoot.border.width
        topLeftRadius: optionalCornerRadius(_roundLeft)
        bottomLeftRadius: optionalCornerRadius(_roundLeft)
        topRightRadius: optionalCornerRadius(_roundRight)
        bottomRightRadius: optionalCornerRadius(_roundRight)
        z: 10
    }
}
