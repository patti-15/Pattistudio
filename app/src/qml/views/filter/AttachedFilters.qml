/*
 * Copyright (c) 2014-2026 Meltytech, LLC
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
import QtQml.Models
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import org.shotcut.qml as Shotcut

Rectangle {
    id: attachedFilters
    property bool selectedCanMoveUp: false
    property bool selectedCanMoveDown: false
    // Patti'studio (owner request): several effects can be selected with
    // Ctrl+click, Shift+click or by dragging over them, and Delete removes them.
    property var selectedRows: []
    property int selectionAnchor: -1

    signal filterClicked(int index)

    // Patti'studio: a composite effect has one visible row. Select its
    // components without changing the filter indices used by the engine.
    property var groups: []
    property int activePart: -1
    function leader(row) {
        const group = groups[row];
        return group ? group.rows[0] : row;
    }
    function rebuild() {
        parts.close();
        groups = attachedfiltersmodel.effectGroups();
        if (activePart >= 0 && activePart < groups.length)
            attachedFiltersView.currentIndex = leader(activePart);
        attachedFiltersView.updateMobility();
    }
    Component.onCompleted: rebuild()
    Connections {
        target: attachedfiltersmodel
        function onModelReset() { attachedFilters.selectedRows = []; Qt.callLater(attachedFilters.rebuild); }
        function onRowsInserted() { Qt.callLater(attachedFilters.rebuild); }
        function onRowsRemoved() { Qt.callLater(attachedFilters.rebuild); }
        function onRowsMoved() { Qt.callLater(attachedFilters.rebuild); }
    }

    Popup {
        id: parts
        property var group: null
        width: Math.min(310, attachedFilters.width)
        height: Math.min(235, choices.contentHeight + 2 * padding)
        padding: 5
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        contentItem: ListView {
            id: choices
            clip: true
            model: parts.group ? parts.group.labels : []
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                required property int index
                required property string modelData
                width: choices.width
                text: modelData
                highlighted: parts.group && parts.group.rows[index] === attachedFilters.activePart
                onClicked: {
                    const row = parts.group.rows[index];
                    parts.close();
                    attachedFilters.filterClicked(row);
                }
                ToolButton {
                    visible: !!parts.group && parts.group.colors
                    height: parent.height
                    width: 30
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: '×'
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr('Remove this color')
                    onClicked: {
                        const row = parts.group.rows[parent.index];
                        parts.close();
                        attachedfiltersmodel.remove(row);
                    }
                }
            }
        }
    }

    function selectOnly(index) {
        selectedRows = index >= 0 ? [index] : [];
        selectionAnchor = index;
    }

    function toggleSelected(index) {
        let rows = selectedRows.slice();
        const at = rows.indexOf(index);
        if (at >= 0)
            rows.splice(at, 1);
        else
            rows.push(index);
        selectedRows = rows;
        selectionAnchor = index;
    }

    function selectRange(from, to) {
        if (from < 0 || to < 0)
            return;
        let rows = [];
        for (let i = Math.min(from, to); i <= Math.max(from, to); i++)
            rows.push(i);
        selectedRows = rows;
    }

    function removeSelected() {
        let rows = selectedRows.length > 0 ? selectedRows.slice() : [attachedFiltersView.currentIndex];
        rows = rows.filter(r => r >= 0 && r < attachedFiltersView.count && !attachedfiltersmodel.isTrackVolumeFilter(r));
        rows.sort((a, b) => b - a);
        selectedRows = [];
        attachedfiltersmodel.removeEffects(rows);
    }

    function setCurrentFilter(index) {
        activePart = index;
        indexDelay.index = index;
        indexDelay.running = true;
    }

    color: activePalette.base

    Timer {
        id: indexDelay

        property int index: 0

        interval: 1
        onTriggered: {
            // Delay the index setting to allow model updates to complete
            attachedFiltersView.currentIndex = attachedFilters.leader(index);
        }
    }

    Component {
        id: filterDelegate

        Rectangle {
            id: background

            // Trick to make the model item available to the dragItem
            property var modelData: model
            property var viewData: ListView
            property int _dragTarget: ListView.view ? ListView.view.dragTarget : -1
            property int _currentIndex: ListView.currentIndex ? ListView.currentIndex : -1

            property var group: attachedFilters.groups[model.index]
            visible: !group || group.rows[0] === model.index
            height: visible ? filterDelegateText.implicitHeight + 4 : 0
            clip: true
            width: parent ? parent.width : undefined
            color: attachedFilters.selectedRows.indexOf(model.index) >= 0 && _currentIndex !== model.index ? Qt.darker(activePalette.highlight, 1.6) : "transparent"
            border.width: 2
            border.color: _dragTarget === model.index ? activePalette.highlight : "transparent"

            RowLayout {
                spacing: 0
                height: parent.height

                CheckBox {
                    id: filterDelegateCheck

                    Layout.topMargin: (parent.height - height) / 2
                    Layout.alignment: Qt.AlignTop
                    enabled: model.pluginType !== Shotcut.Metadata.Link
                    opacity: enabled ? 1 : 0.5
                    checkState: model.checkState

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            attachedfiltersmodel.toggleEffect(model.index);
                        }
                    }
                }

                Label {
                    id: filterDelegateText

                    text: background.group ? (background.group.rows.length > 1 ? '▾  ' : '') + background.group.title : model.display
                    elide: Text.ElideRight
                    Layout.maximumWidth: Math.max(40, background.width - 35)
                    color: _currentIndex === model.index ? activePalette.highlightedText : activePalette.windowText
                    width: background.ListView.width - 23
                    Layout.alignment: Qt.AlignTop

                    MouseArea {
                        id: mouseArea

                        anchors.fill: parent
                        onDoubleClicked: {
                            attachedfiltersmodel.toggleEffect(model.index);
                        }
                        onClicked: filterClicked(model.index)
                    }
                }
            }
        }
    }

    Component {
        id: sectionDelegate

        Item {
            height: sectionText.implicitHeight + 4
            width: parent ? parent.width : undefined

            Rectangle {
                anchors.fill: parent
                color: activePalette.alternateBase
            }

            Label {
                id: sectionText

                anchors.fill: parent
                anchors.topMargin: 2
                anchors.leftMargin: 4
                text: section
                color: activePalette.windowText
                font.bold: true
            }
        }
    }

    ScrollView {
        anchors.fill: parent
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.horizontal.height: 0
        ScrollBar.vertical.policy: ScrollBar.AlwaysOn
        ScrollBar.vertical.visible: contentHeight > height
        ScrollBar.vertical.width: 16
        ScrollBar.vertical.contentItem: Rectangle {
            color: (palette.windowText.hsvValue > palette.window.hsvValue) ? Qt.lighter(palette.window, 2) : Qt.darker(palette.window)
            radius: width / 2
        }
        ScrollBar.vertical.background: Rectangle {
            color: parent.palette.alternateBase
        }

        ListView {
            id: attachedFiltersView

            property int dragTarget: -1

            function possiblySelectFirstFilter() {
                if (count > 0 && currentIndex === -1) {
                    currentIndex = 0;
                    filterClicked(currentIndex);
                }
            }

            function updateMobility() {
                if (currentIndex >= 0 && count > 1 && !attachedFilters.groups[currentIndex]
                        && itemAtIndex(currentIndex)) {
                    let currentSection = attachedFiltersView.itemAtIndex(currentIndex).ListView.section;
                    if (currentIndex <= 0 || !itemAtIndex(currentIndex - 1) || attachedFilters.groups[currentIndex - 1]) {
                        selectedCanMoveUp = false;
                    } else {
                        let prevSection = attachedFiltersView.itemAtIndex(currentIndex - 1).ListView.section;
                        selectedCanMoveUp = currentSection === prevSection;
                    }
                    if (currentIndex >= attachedFiltersView.count - 1 || attachedFilters.groups[currentIndex + 1]) {
                        selectedCanMoveDown = false;
                    } else {
                        let item = attachedFiltersView.itemAtIndex(currentIndex + 1);
                        if (item) {
                            let nextSection = attachedFiltersView.itemAtIndex(currentIndex + 1).ListView.section;
                            selectedCanMoveDown = currentSection === nextSection;
                        } else {
                            selectedCanMoveDown = false;
                        }
                    }
                } else {
                    selectedCanMoveUp = false;
                    selectedCanMoveDown = false;
                }
            }

            anchors.fill: parent
            model: attachedfiltersmodel
            delegate: filterDelegate
            boundsBehavior: Flickable.StopAtBounds
            snapMode: atYBeginning || moving ? ListView.NoSnap : ListView.SnapToItem
            currentIndex: -1
            focus: true
            section.property: "typeDisplay"
            section.delegate: sectionDelegate
            spacing: 0
            highlightMoveVelocity: 1000
            Component.onCompleted: {
                model.modelReset.connect(positionViewAtBeginning);
                updateMobility();
            }
            onCurrentIndexChanged: {
                possiblySelectFirstFilter();
                positionViewAtIndex(currentIndex, ListView.Contain);
                updateMobility();
            }
            onCountChanged: {
                attachedFilters.selectedRows = [];
                possiblySelectFirstFilter();
            }
            Keys.onShortcutOverride: event => {
                event.accepted = (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace);
            }
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) {
                    attachedFilters.removeSelected();
                    event.accepted = true;
                }
            }

            MouseArea {
                property int oldIndex: -1
                property int pressIndex: -1
                property point grabPos: Qt.point(0, 0)
                property string grabSection: ""

                function beginDrag() {
                    const clickedIndex = attachedFiltersView.indexAt(mouseX, mouseY);
                    if (clickedIndex < 0 || attachedFilters.groups[clickedIndex] || attachedfiltersmodel.isTrackVolumeFilter(clickedIndex))
                        return;
                    preventStealing = true;
                    var grabbedItem = attachedFiltersView.itemAt(mouseX, mouseY);
                    oldIndex = clickedIndex;
                    grabPos = Qt.point(mouseX - grabbedItem.x, mouseY - grabbedItem.y);
                    grabSection = grabbedItem.viewData.section;
                    dragItem.model = grabbedItem.modelData;
                    dragItem.sourceComponent = filterDelegate;
                    dragItem.x = mouseX - grabPos.x;
                    dragItem.y = mouseY - grabPos.y;
                    filterClicked(oldIndex);
                    attachedFiltersView.dragTarget = oldIndex;
                    cursorShape = Qt.DragMoveCursor;
                    autoScrollTimer.running = true;
                }

                function endDrag() {
                    oldIndex = -1;
                    attachedFiltersView.dragTarget = -1;
                    dragItem.sourceComponent = null;
                    cursorShape = Qt.ArrowCursor;
                    autoScrollTimer.running = false;
                    preventStealing = false;
                }

                function updateDragTarget() {
                    var mouseItem = attachedFiltersView.itemAt(mouseX, mouseY);
                    if (mouseItem && !mouseItem.group && mouseItem.viewData.section === grabSection) {
                        dragItem.x = mouseX - grabPos.x;
                        dragItem.y = mouseY - grabPos.y - attachedFiltersView.contentY;
                        attachedFiltersView.dragTarget = attachedFiltersView.indexAt(mouseX, mouseY);
                    }
                }

                propagateComposedEvents: true
                anchors.fill: attachedFiltersView.contentItem
                z: 1
                onPressed: mouse => {
                    attachedFiltersView.forceActiveFocus();
                    pressIndex = attachedFiltersView.indexAt(mouseX, mouseY);
                }
                onClicked: mouse => {
                    let index = attachedFiltersView.indexAt(mouseX, mouseY);
                    if (index < 0) {
                        return;
                    }
                    if (mouse.modifiers & Qt.ControlModifier)
                        attachedFilters.toggleSelected(index);
                    else if ((mouse.modifiers & Qt.ShiftModifier) && attachedFilters.selectionAnchor >= 0)
                        attachedFilters.selectRange(attachedFilters.selectionAnchor, index);
                    else
                        attachedFilters.selectOnly(index);
                    const group = attachedFilters.groups[index];
                    if (group && mouse.x >= 20 && group.rows.length > 1 && !mouse.modifiers) {
                        parts.group = group;
                        parts.y = Math.max(0, mouse.y - attachedFiltersView.contentY);
                        parts.open();
                        return;
                    }
                    filterClicked(index);
                    mouse.accepted = false;
                }
                onPressAndHold: {
                    if (oldIndex === -1)
                        beginDrag();
                }
                onReleased: mouse => {
                    if (oldIndex !== -1 && attachedFiltersView.dragTarget !== -1 && oldIndex !== attachedFiltersView.dragTarget) {
                        const newIndex = attachedFiltersView.dragTarget;
                        attachedfiltersmodel.move(oldIndex, newIndex);
                        endDrag();
                        filterClicked(newIndex);
                    } else {
                        endDrag();
                    }
                    mouse.accepted = true;
                }
                onPositionChanged: {
                    // Dragging selects a range; press and hold first to reorder.
                    if (oldIndex === -1) {
                        const index = attachedFiltersView.indexAt(mouseX, mouseY);
                        if (pressIndex >= 0 && index >= 0)
                            attachedFilters.selectRange(pressIndex, index);
                        return;
                    }
                    updateDragTarget();
                }
                onCanceled: endDrag()

                Timer {
                    id: autoScrollTimer

                    interval: 500
                    running: false
                    repeat: true
                    onTriggered: {
                        // Make sure previous and next indices are always visible
                        var nextIndex = attachedFiltersView.dragTarget + 1;
                        var prevIndex = attachedFiltersView.dragTarget - 1;
                        if (nextIndex < attachedFiltersView.count) {
                            attachedFiltersView.positionViewAtIndex(nextIndex, ListView.Contain);
                            parent.updateDragTarget();
                        }
                        if (prevIndex >= 0) {
                            attachedFiltersView.positionViewAtIndex(prevIndex, ListView.Contain);
                            parent.updateDragTarget();
                        }
                    }
                }
            }

            Loader {
                id: dragItem

                // Emulate the delegate properties added by ListView
                property var model: Object()

                onLoaded: {
                    item.color = activePalette.highlight;
                    item.opacity = 0.5;
                    item.width = attachedFiltersView.width;
                }
            }

            highlight: Rectangle {
                color: activePalette.highlight
                width: parent ? parent.width : undefined
            }
        }
    }
}
