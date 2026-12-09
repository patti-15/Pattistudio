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
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Shotcut.Controls as Shotcut
import org.shotcut.qml as Shotcut

Rectangle {
    id: root

    property int selectedIndex: Shotcut.Filter.NoCurrentFilter

    signal currentFilterRequested(int attachedIndex)
    signal copyFilterRequested
    signal addonFilterMetadataHelpRequested(string service)

    function clearCurrentFilter() {
        if (filterConfig.item) {
            filterConfig.item.width = 1;
            filterConfig.item.height = 1;
        }
        filterConfig.source = "";
    }

    function setCurrentFilter(index) {
        clearCurrentFilter();
        attachedFilters.setCurrentFilter(index);
        selectedIndex = index;
        filterConfig.source = metadata ? metadata.qmlFilePath : "";
    }

    function openFilterMenu() {
        if (attachedfiltersmodel.isProducerSelected)
            filterMenu.open();
    }

    function _setLayout() {
        // Patti'studio: stack the effect list over its settings (Premiere Effect
        // Controls) unless the panel is wide enough for both side by side.
        if (width < 700 || height > width - attachedFilters.minimumWidth)
            root.state = "portrait";
        else
            root.state = "landscape";
    }

    color: activePalette.window
    width: 400
    onWidthChanged: _setLayout()
    onHeightChanged: _setLayout()
    states: [
        State {
            name: "landscape"

            AnchorChanges {
                target: filterConfigScrollView

                anchors {
                    top: quickRow.bottom
                    bottom: root.bottom
                    left: attachedContainer.right
                    right: root.right
                }
            }

            PropertyChanges {
                target: attachedContainer
                width: attachedFilters.minimumWidth
                height: root.height - titleBackground.height - titleBackground.anchors.topMargin - titleBackground.anchors.bottomMargin - quickRow.height - quickRow.anchors.topMargin - attachedContainer.anchors.topMargin - attachedContainer.anchors.bottomMargin
            }
        },
        State {
            name: "portrait"

            AnchorChanges {
                target: filterConfigScrollView

                anchors {
                    top: attachedContainer.bottom
                    bottom: root.bottom
                    left: root.left
                    right: root.right
                }
            }

            PropertyChanges {
                target: attachedContainer
                width: titleBackground.width
                height: 140
            }
        }
    ]

    SystemPalette {
        id: activePalette
    }

    Rectangle {
        id: titleBackground

        color: '#26262b' // Patti'studio: same quiet title pill as Properties
        border.color: '#8a0f22'
        border.width: 1
        visible: attachedfiltersmodel.producerTitle != ""
        radius: 12

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            bottom: titleLabel.bottom
            topMargin: 10
            leftMargin: 10
            rightMargin: 10
        }
    }

    Label {
        id: titleLabel

        text: attachedfiltersmodel.producerTitle
        elide: Text.ElideLeft
        color: activePalette.windowText
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
        topPadding: 4
        bottomPadding: 3

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
            topMargin: 10
            leftMargin: 10
            rightMargin: 10
        }
    }

    // Patti'studio: Premiere-like essentials. One click adds the effect to the
    // selected clip, or selects it when the clip already has it.
    RowLayout {
        id: quickRow

        spacing: 4

        anchors {
            top: titleBackground.bottom
            left: parent.left
            right: parent.right
            topMargin: 6
            leftMargin: 10
            rightMargin: 10
        }

        Repeater {
            model: [
                { "label": qsTr("Motion"), "id": "affineSizePosition", "tip": qsTr("Position, scale and rotation") },
                { "label": qsTr("Opacity"), "id": "brightnessOpacity", "tip": qsTr("Opacity (transparency)") },
                { "label": qsTr("Crop"), "id": "cropEdges", "tip": qsTr("Crop the edges; the picture stays in place") },
                { "label": qsTr("Basic 3D"), "id": "basic3d", "tip": qsTr("Swivel, tilt and distance") }
            ]

            Shotcut.Button {
                required property var modelData

                Layout.fillWidth: true
                text: modelData.label
                enabled: attachedfiltersmodel.isProducerSelected
                opacity: enabled ? 1 : 0.5
                onClicked: attachedfiltersmodel.addById(modelData.id)

                Shotcut.HoverTip {
                    text: modelData.tip
                }
            }
        }
    }

    GridLayout {
        id: attachedContainer

        columns: children.length - 1

        anchors {
            top: quickRow.bottom
            left: parent.left
            leftMargin: 10
            rightMargin: 10
            topMargin: 6
            bottomMargin: 4
        }

        AttachedFilters {
            id: attachedFilters

            property int minimumWidth: 250

            Layout.columnSpan: parent.columns
            Layout.fillWidth: true
            Layout.fillHeight: true
            onFilterClicked: index => {
                root.currentFilterRequested(index);
            }

            Label {
                anchors.centerIn: parent
                text: qsTr("Select a clip")
                color: activePalette.text
                visible: !attachedfiltersmodel.isProducerSelected
            }
        }

        Shotcut.Button {
            id: addButton

            implicitWidth: height
            icon.name: 'list-add'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/list-add.png'
            enabled: attachedfiltersmodel.isProducerSelected
            opacity: enabled ? 1 : 0.5
            onClicked: {
                if (application.confirmOutputFilter())
                    filterMenu.open();
            }

            Shotcut.HoverTip {
                text: qsTr('Add a filter') + application.actionFirstShortcut('filtersAddFilterAction')
            }
        }

        Shotcut.Button {
            id: removeButton

            implicitWidth: height
            icon.name: 'list-remove'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/list-remove.png'
            enabled: selectedIndex > Shotcut.Filter.NoCurrentFilter
            opacity: enabled ? 1 : 0.5
            onClicked: {
                // Patti'studio: removes every selected effect.
                attachedFilters.removeSelected();
            }

            Shotcut.HoverTip {
                text: qsTr('Remove selected filter') + application.actionFirstShortcut('filtersRemoveFilterAction')
            }
        }

        // separator
        Shotcut.Button {
            enabled: false
            implicitWidth: 1
            implicitHeight: 20
        }

        Shotcut.Button {
            id: copyButton

            implicitWidth: height
            icon.name: 'edit-copy'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/edit-copy.png'
            enabled: selectedIndex > Shotcut.Filter.NoCurrentFilter
            opacity: enabled ? 1 : 0.5
            onClicked: root.copyFilterRequested()

            Shotcut.HoverTip {
                text: qsTr('Copy filters') + application.actionFirstShortcut('filtersCopyFiltersAction')
            }
        }

        Shotcut.Button {
            id: pasteButton

            implicitWidth: height
            enabled: attachedfiltersmodel.isProducerSelected
            opacity: enabled ? 1 : 0.5
            icon.name: 'edit-paste'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/edit-paste.png'
            onClicked: attachedfiltersmodel.pasteFilters()

            Shotcut.HoverTip {
                text: qsTr('Paste filters') + application.actionFirstShortcut('filtersPasteFiltersAction')
            }
        }

        Shotcut.Button {
            id: filterSetButton

            implicitWidth: height
            icon.name: 'server-database'
            icon.source: 'qrc:///icons/oxygen/32x32/places/server-database.png'
            enabled: selectedIndex > Shotcut.Filter.NoCurrentFilter
            opacity: enabled ? 1 : 0.5
            onClicked: copyFiltersDialog.show()

            Shotcut.HoverTip {
                text: qsTr('Save a filter set')
            }
        }

        // separator
        Shotcut.Button {
            visible: false
            enabled: false
            implicitWidth: 1
            implicitHeight: 20
        }

        Shotcut.Button {
            id: moveUpButton
            visible: false // Patti'studio: reorder by dragging in the list

            implicitWidth: height
            enabled: attachedFilters.selectedCanMoveUp && !attachedfiltersmodel.isTrackVolumeFilter(selectedIndex)
            opacity: enabled ? 1 : 0.5
            icon.name: 'lift'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/lift.png'
            onClicked: {
                const newIndex = selectedIndex - 1;
                attachedfiltersmodel.move(selectedIndex, newIndex);
                selectedIndex = newIndex;
                root.currentFilterRequested(newIndex);
            }

            Shotcut.HoverTip {
                text: qsTr('Move filter up')
            }
        }

        Shotcut.Button {
            id: moveDownButton
            visible: false // Patti'studio: reorder by dragging in the list

            implicitWidth: height
            enabled: attachedFilters.selectedCanMoveDown && !attachedfiltersmodel.isTrackVolumeFilter(selectedIndex)
            opacity: enabled ? 1 : 0.5
            icon.name: 'overwrite'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/overwrite.png'
            onClicked: {
                const newIndex = selectedIndex + 1;
                attachedfiltersmodel.move(selectedIndex, newIndex);
                selectedIndex = newIndex;
                root.currentFilterRequested(newIndex);
            }

            Shotcut.HoverTip {
                text: qsTr('Move filter down')
            }
        }

        // separator
        Shotcut.Button {
            enabled: false
            implicitWidth: 1
            implicitHeight: 20
        }

        Shotcut.Button {
            id: deselectButton

            implicitWidth: height
            icon.name: 'window-close'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/window-close.png'
            enabled: selectedIndex > Shotcut.Filter.NoCurrentFilter
            opacity: enabled ? 1 : 0.5
            onClicked: {
                clearCurrentFilter();
                attachedFilters.setCurrentFilter(Shotcut.Filter.DeselectCurrentFilter);
                selectedIndex = Shotcut.Filter.NoCurrentFilter;
                filter.deselect();
            }

            Shotcut.HoverTip {
                text: qsTr('Deselect the filter')
            }
        }

        // Patti'studio: the Keyframes panel is hidden by default and opened
        // from here (or by turning on keyframes for a parameter).
        Shotcut.Button {
            id: keyframesButton

            implicitWidth: height
            icon.name: 'chronometer'
            icon.source: 'qrc:///icons/oxygen/32x32/actions/chronometer.png'
            onClicked: application.triggerAction('pattistudioShowKeyframes')

            Shotcut.HoverTip {
                text: qsTr('Show the Keyframes panel')
            }
        }

        Item {
            Layout.fillWidth: true
        }
    }

    Flickable {
        // scroll bar
        id: filterConfigScrollView

        function expandWidth() {
            if (filterConfig.item)
                filterConfig.item.width = Math.max(filterConfig.minimumWidth, filterConfigScrollView.width - 20);
        }

        clip: true
        interactive: true
        boundsBehavior: Flickable.StopAtBounds
        anchors.bottomMargin: 16
        anchors.rightMargin: 16
        contentWidth: filterConfig.item ? filterConfig.item.width + 16 : 0
        contentHeight: filterConfig.item ? filterConfig.item.height + 16 : 0
        onWidthChanged: expandWidth()

        Loader {
            id: filterConfig

            property int minimumWidth: 0

            enabled: !filterMenu.visible
            onLoaded: {
                minimumWidth = item.width;
                filterConfigScrollView.expandWidth();
            }
        }

        ScrollBar.horizontal: Shotcut.HorizontalScrollBar {
            policy: ScrollBar.AlwaysOn
            visible: filterConfigScrollView.contentWidth > filterConfigScrollView.width
            parent: filterConfigScrollView.parent
            anchors.top: filterConfigScrollView.bottom
            anchors.left: filterConfigScrollView.left
            anchors.right: filterConfigScrollView.right
        }

        ScrollBar.vertical: Shotcut.VerticalScrollBar {
            policy: ScrollBar.AlwaysOn
            visible: filterConfigScrollView.contentHeight > filterConfigScrollView.height
            parent: filterConfigScrollView.parent
            anchors.top: filterConfigScrollView.top
            anchors.left: filterConfigScrollView.right
            anchors.bottom: filterConfigScrollView.bottom
        }
    }

    FilterMenu {
        id: filterMenu

        z: 1
        onFilterSelected: index => {
            attachedfiltersmodel.add(metadatamodel.get(index));
        }

        anchors {
            top: titleBackground.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            topMargin: attachedContainer.anchors.topMargin
        }
    }

    CopyFiltersDialog {
        id: copyFiltersDialog
    }

    Connections {
        ignoreUnknownSignals: true

        function onMetadataHelpRequested(service) {
            root.addonFilterMetadataHelpRequested(service);
        }

        target: filterConfig.item
    }

    Connections {
        function onIsProducerSelectedChanged() {
            filterMenu.close();
        }

        target: attachedfiltersmodel
    }
}
