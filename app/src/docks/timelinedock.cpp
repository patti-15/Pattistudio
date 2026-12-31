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

#include "timelinedock.h"
#include "playlistdock.h" // Patti'studio: Saved Cuts
#include "cinematicmotion.h"
#include <QMimeData>
#include "commands/filtercommands.h"
#include "docks/elementsdock.h"
#include "brandlogo.h"
#include "charactercutout.h"
#include "dialogs/regionmaskdialog.h"
#include "frameeffect.h"
#include "youtubechapters.h"

#include "Logger.h"
#include "abstractproducerwidget.h"
#include "actions.h"
#include "commands/timelinecommands.h"
#include "controllers/filtercontroller.h"
#include "models/attachedfiltersmodel.h"
#include "dialogs/alignaudiodialog.h"
#include "dialogs/audiomixingassistantdialog.h"
#include "dialogs/durationdialog.h"
#include "dialogs/editmarkerdialog.h"
#include "dialogs/longuitask.h"
#include "dialogs/resourcedialog.h"
#include "jobs/meltjob.h"
#include "mainwindow.h"
#include "models/audiolevelstask.h"
#include "models/multitrackmodel.h"
#include "proxymanager.h"
#include "qmltypes/qmlapplication.h"
#include "qmltypes/qmlutilities.h"
#include "qmltypes/qmlview.h"
#include "qmltypes/thumbnailprovider.h"
#include "settings.h"
#include "beatdetector.h"
#include "dialogs/statcarddialog.h"
#include "shotcut_mlt_properties.h"
#include "util.h"
#include "widgets/blipproducerwidget.h"
#include "widgets/colorbarswidget.h"
#include "widgets/colorproducerwidget.h"
#include "widgets/countproducerwidget.h"
#include "widgets/docktoolbar.h"
#include "widgets/glaxnimateproducerwidget.h"
#include "widgets/noisewidget.h"
#include "widgets/textproducerwidget.h"
#include "widgets/toneproducerwidget.h"

#include <QAction>
#include <QInputDialog>
#include <QFileDialog>
#include <QKeyEvent>
#include <QXmlStreamReader>
#include <MltChain.h>
#include <QApplication>
#include <QActionGroup>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QMenu>
#include <QMessageBox>
#include <QSettings>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <cmath>
#include <QUndoStack>
#include <memory>
#include <QMessageBox>
#include <QProcess>
#include <limits>
#include <QPixmap>
#include <QProgressBar>
#include <QRegularExpression>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWidget>
#include <QSlider>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <qlistwidget.h>

#include <QtMath>
#include <cmath>
#include <functional>

static const char *kFileUrlProtocol = "file://";
static const char *kFilesUrlDelimiter = ",file://";
static const int kRecordingTimerIntervalMs = 1000;

namespace {

struct PendingTransitionState
{
    int duration = 0;
    int rightIn = -1;
    Mlt::Producer rightClip;
};

static bool isTransitionClipboardClip(const Mlt::ClipInfo &info)
{
    return info.producer && info.producer->is_valid()
           && info.producer->get(kShotcutTransitionProperty);
}

static int transitionClipboardDuration(const Mlt::ClipInfo &info)
{
    return qMax(1, info.frame_count);
}

static void clearPendingTransition(PendingTransitionState &state)
{
    state.duration = 0;
    state.rightIn = -1;
    state.rightClip = Mlt::Producer();
}

static void beginPendingTransition(PendingTransitionState &state, const Mlt::ClipInfo &info)
{
    state.duration = transitionClipboardDuration(info);
    state.rightIn = -1;
    state.rightClip = Mlt::Producer();
    Mlt::Tractor transition(*info.producer);
    QScopedPointer<Mlt::Producer> transitionRight(transition.track(1));
    if (transitionRight && transitionRight->is_valid()) {
        state.rightIn = transitionRight->get_in();
        state.rightClip = Mlt::Producer(*transitionRight);
    }
}

static bool matchesPendingTransitionRight(PendingTransitionState &state, Mlt::Producer &clip)
{
    return state.duration > 0 && state.rightIn >= 0 && state.rightClip.is_valid()
           && clip.same_clip(state.rightClip);
}

static void applyTransitionAwareInOut(Mlt::Producer &clip,
                                      const Mlt::ClipInfo &info,
                                      bool matchesPendingTransition,
                                      int pendingTransitionRightIn)
{
    if (matchesPendingTransition)
        clip.set_in_and_out(qMin(pendingTransitionRightIn, info.frame_out), info.frame_out);
    else
        clip.set_in_and_out(info.frame_in, info.frame_out);
}

} // namespace

/*!
    \qmltype TimelineDock
    \inqmlmodule org.shotcut.qml
    \brief The timeline dock controller, available as the \c timeline context property.

    \c timeline is injected into the Timeline QML view and exposes properties and
    methods for querying and controlling clip selection, the playhead position,
    the current track, and audio recording.
*/

/*!
    \qmlsignal TimelineDock::currentTrackChanged()
    \brief Emitted when \l currentTrack changes.
*/

/*!
    \qmlsignal TimelineDock::selectionChanged()
    \brief Emitted when the clip \l selection changes.
*/

/*!
    \qmlsignal TimelineDock::positionChanged(int position)
    \brief Emitted when the playhead time \a position changes.
*/

/*!
    \qmlsignal TimelineDock::loopChanged()
    \brief Emitted when the loop region start or end time changes.
*/

/*!
    \qmlsignal TimelineDock::clipOpened(var producer)
    \brief Emitted when a clip is opened for source preview. \a producer is the opened clip's producer.
*/

/*!
    \qmlsignal TimelineDock::showStatusMessage(string message)
    \brief Emitted to request a \a message be shown in the status bar.
*/

/*!
    \qmlsignal TimelineDock::durationChanged()
    \brief Emitted when the total timeline duration changes.
*/

/*!
    \qmlsignal TimelineDock::isRecordingChanged(bool recording)
    \brief Emitted when recording starts or stops. \a recording is \c true when recording begins.
*/

/*!
    \qmlproperty int TimelineDock::position
    \brief The current playhead position in frames. Settable — setting this seeks the player.
*/

/*!
    \qmlproperty bool TimelineDock::isRecording
    \brief \c true when audio recording is in progress. Read-only.
*/

/*!
    \qmlproperty int TimelineDock::loopStart
    \brief The start frame of the current loop region, or \c -1 if no loop is set. Read-only.
*/

/*!
    \qmlproperty int TimelineDock::loopEnd
    \brief The end frame of the current loop region, or \c -1 if no loop is set. Read-only.
*/

/*!
    \qmlmethod bool TimelineDock::isMultitrackSelected()
    \brief Returns \c true if the timeline output is currently selected.
*/

/*!
    \qmlmethod int TimelineDock::selectedTrack()
    \brief Returns the index of the selected track when a single track is selected,
    or \c -1 otherwise.
*/

/*!
    \qmlmethod bool TimelineDock::isFloating()
    \brief Returns \c true if the timeline dock is currently floating (undocked).
*/

TimelineDock::TimelineDock(QWidget *parent)
    : QDockWidget(parent)
    , m_quickView(QmlUtilities::sharedEngine(), this)
    , m_subtitlesModel()
    , m_subtitlesSelectionModel(&m_subtitlesModel)
{
    LOG_DEBUG() << "begin";
    m_selection.selectedTrack = -1;
    m_selection.isMultitrackSelected = false;

    setObjectName("TimelineDock");
    QDockWidget::setWindowTitle(tr("Timeline"));
    resize(400, 300);
    setMinimumSize(QSize(200, 120));
    setAcceptDrops(true);
    QIcon icon = QIcon::fromTheme("view-time-schedule",
                                  QIcon(":/icons/oxygen/32x32/actions/view-time-schedule.png"));
    setWhatsThis("https://forum.shotcut.org/t/about-the-timeline/12952/1");

    toggleViewAction()->setIcon(icon);
    setupActions();

    m_mainMenu = new QMenu(tr("Timeline"), this);
    QMenu *trackOperationsMenu = new QMenu(tr("Track Operations"), this);
    trackOperationsMenu->addAction(Actions["timelineAddAudioTrackAction"]);
    trackOperationsMenu->addAction(Actions["timelineAddVideoTrackAction"]);
    trackOperationsMenu->addAction(Actions["timelineAddGraphicsTrackAction"]);
    trackOperationsMenu->addAction(Actions["timelineAddEffectsTrackAction"]);
    {
        // Patti'studio TIMELINE-004: Track Kind of the current video track.
        QMenu *kindMenu = trackOperationsMenu->addMenu(tr("Track Kind"));
        auto kindGroup = new QActionGroup(kindMenu);
        const QList<QPair<QString, QString>> kinds{{"video", tr("Video")},
                                                   {"graphics", tr("Graphics")},
                                                   {"effects", tr("Effects")}};
        for (const auto &k : kinds) {
            QAction *a = kindMenu->addAction(k.second);
            a->setCheckable(true);
            a->setData(k.first);
            kindGroup->addAction(a);
            connect(a, &QAction::triggered, this, [this, a]() {
                setTrackKind(currentTrack(), a->data().toString());
            });
        }
        connect(kindMenu, &QMenu::aboutToShow, this, [this, kindMenu]() {
            const QString kind = m_model.getTrackKind(currentTrack());
            for (auto a : kindMenu->actions()) {
                a->setEnabled(kind != "audio" && !kind.isEmpty());
                a->setChecked(a->data().toString() == kind);
            }
        });
    }
    trackOperationsMenu->addAction(Actions["timelineInsertTrackAction"]);
    trackOperationsMenu->addAction(Actions["timelineRemoveTrackAction"]);
    trackOperationsMenu->addAction(Actions["timelineMoveTrackUpAction"]);
    trackOperationsMenu->addAction(Actions["timelineMoveTrackDownAction"]);
    trackOperationsMenu->addAction(Actions["timelineToggleTrackHiddenAction"]);
    trackOperationsMenu->addAction(Actions["timelineToggleOtherTracksHiddenAction"]);
    trackOperationsMenu->addAction(Actions["timelineToggleTrackLockedAction"]);
    trackOperationsMenu->addAction(Actions["timelineToggleTrackMuteAction"]);
    trackOperationsMenu->addAction(Actions["timelineToggleOtherTracksMuteAction"]);
    trackOperationsMenu->addAction(Actions["timelineToggleTrackBlendingAction"]);
    m_mainMenu->addMenu(trackOperationsMenu);
    QMenu *trackHeightMenu = new QMenu(tr("Track Height"), this);
    trackHeightMenu->addAction(Actions["timelineTracksShorterAction"]);
    trackHeightMenu->addAction(Actions["timelineTracksTallerAction"]);
    trackHeightMenu->addAction(Actions["timelineResetTrackHeightAction"]);
    m_mainMenu->addMenu(trackHeightMenu);
    QMenu *selectionMenu = new QMenu(tr("Selection"), this);
    selectionMenu->addAction(Actions["timelineSelectAllAction"]);
    selectionMenu->addAction(Actions["timelineSelectAllOnTrackAction"]);
    selectionMenu->addAction(Actions["timelineSelectNoneAction"]);
    selectionMenu->addAction(Actions["timelineSelectNextClipAction"]);
    selectionMenu->addAction(Actions["timelineSelectPrevClipAction"]);
    selectionMenu->addAction(Actions["timelineSelectClipAboveAction"]);
    selectionMenu->addAction(Actions["timelineSelectClipBelowAction"]);
    selectionMenu->addAction(Actions["timelineSelectClipUnderPlayheadAction"]);
    selectionMenu->addAction(Actions["timelineCurrentTrackAboveAction"]);
    selectionMenu->addAction(Actions["timelineCurrentTrackBelowAction"]);
    selectionMenu->addAction(Actions["timelineGroupAction"]);
    m_mainMenu->addMenu(selectionMenu);
    QMenu *editMenu = new QMenu(tr("Edit"), this);
    editMenu->addAction(Actions["timelinePasteAction"]);
    editMenu->addAction(Actions["timelineAppendAction"]);
    editMenu->addAction(Actions["timelineOverwriteAction"]);
    editMenu->addAction(Actions["timelineReplaceAction"]);
    editMenu->addAction(Actions["timelineRecordAudioAction"]);
    editMenu->addAction(Actions["playerSetInAction"]);
    editMenu->addAction(Actions["playerSetOutAction"]);
    editMenu->addAction(Actions["timelineNudgeForwardAction"]);
    editMenu->addAction(Actions["timelineNudgeBackwardAction"]);
    editMenu->addAction(Actions["timelineRippleTrimClipInAction"]);
    editMenu->addAction(Actions["timelineRippleTrimClipOutAction"]);
    editMenu->addAction(Actions["timelineSplitAction"]);
    editMenu->addAction(Actions["timelineSplitAllTracksAction"]);
    editMenu->addAction(Actions["timelineAudioMixingAssistantAction"]);
    editMenu->addAction(Actions["timelineApplyCopiedFiltersAction"]);
    editMenu->addAction(Actions["timelineFreezeFrameAction"]);
    // Patti'studio: in the main menu too, so Ctrl+R and Ctrl+L work as keys
    // (actions only in the right-click menu never get their shortcut).
    editMenu->addAction(Actions["timelineSpeedDurationAction"]);
    editMenu->addAction(Actions["timelineApplyDefaultTransitionAction"]);
    editMenu->addAction(Actions["timelineDetachAudioAction"]);
    m_mainMenu->addMenu(editMenu);
    QMenu *viewMenu = new QMenu(tr("View"), this);
    viewMenu->addAction(Actions["timelineZoomOutAction"]);
    viewMenu->addAction(Actions["timelineZoomInAction"]);
    viewMenu->addAction(Actions["timelineZoomFitAction"]);
    viewMenu->addAction(Actions["timelinePropertiesAction"]);
    viewMenu->addSeparator();
    viewMenu->addAction(Actions["timelineSnapAction"]);
    viewMenu->addAction(Actions["timelineScrubDragAction"]);
    viewMenu->addAction(Actions["timelineRippleAction"]);
    viewMenu->addAction(Actions["timelineRippleAllTracksAction"]);
    viewMenu->addAction(Actions["timelineRippleMarkersAction"]);
    m_mainMenu->addMenu(viewMenu);
    QMenu *markerMenu = new QMenu(tr("Marker"), this);
    markerMenu->addAction(Actions["timelineMarkerAction"]);
    markerMenu->addAction(Actions["timelineRedMarkerAction"]);
    markerMenu->addAction(Actions["timelineYellowMarkerAction"]);
    markerMenu->addAction(Actions["timelineBlueMarkerAction"]);
    markerMenu->addAction(Actions["timelineGreenMarkerAction"]);
    markerMenu->addAction(Actions["timelinePrevMarkerAction"]);
    markerMenu->addAction(Actions["timelineNextMarkerAction"]);
    markerMenu->addAction(Actions["timelineDeleteMarkerAction"]);
    markerMenu->addAction(Actions["timelineMarkSelectedClipAction"]);
    markerMenu->addAction(Actions["timelineDetectScenesAction"]);
    markerMenu->addAction(Actions["timelineDetectSilenceAction"]);
    markerMenu->addAction(Actions["timelineDetectBlackAction"]);
    markerMenu->addAction(Actions["timelineMarkBeatsAction"]);
    markerMenu->addAction(Actions["timelineSplitAtMarkersAction"]);
    markerMenu->addAction(Actions["timelineRepeatEffectOnMarkersAction"]);
    markerMenu->addAction(Actions["timelineCycleMarkerColorAction"]);
    markerMenu->addAction(Actions["timelineCopyYouTubeChaptersAction"]);
    m_mainMenu->addMenu(markerMenu);
    Actions.loadFromMenu(m_mainMenu);

    // Patti'studio: Premiere-like clip menu; the common commands first, the
    // rest under "More".
    m_clipMenu = new QMenu(tr("Timeline Clip"), this);
    m_clipMenu->addAction(Actions["timelineCutAction"]);
    m_clipMenu->addAction(Actions["timelineCopyAction"]);
    m_clipMenu->addAction(Actions["timelineDeleteAction"]);
    m_clipMenu->addAction(Actions["timelineLiftAction"]);
    // Patti'studio: keep a visible route from both timeline menus.
    auto cuts = selectionMenu->addMenu(tr("Saved Cuts"));
    cuts->addAction(tr("Choose Saved Cuts..."), this, &TimelineDock::chooseSavedCuts);
    cuts->addSeparator();
    cuts->addAction(tr("Copy Selected to Saved Cuts"), this, [this] { moveToSavedCuts(false, true); });
    cuts->addAction(tr("Move Selected to Saved Cuts"), this, [this] { moveToSavedCuts(false); });
    cuts->addAction(tr("Move All Clips to Saved Cuts"), this, [this] { moveToSavedCuts(true); });
    m_clipMenu->addMenu(cuts);
    m_clipMenu->addSeparator();
    m_clipMenu->addAction(Actions["timelineSplitAction"]);
    m_clipMenu->addAction(Actions["timelineSplitAtMarkersAction"]);
    m_clipMenu->addAction(Actions["timelineRepeatEffectOnMarkersAction"]);
    m_clipMenu->addAction(Actions["timelineDetachAudioAction"]);
    m_clipMenu->addAction(Actions["timelineGroupAction"]);
    m_clipMenu->addAction(tr("Nest Selected Clips..."), this, &TimelineDock::nestSelectedClips);
    // Patti'studio: owner request 2026-12-16, moved here from Pattimage.
    m_clipMenu->addAction(tr("Cut Out Moving Character..."), this, &TimelineDock::cutOutCharacter);
    m_clipMenu->addAction(tr("Region Mask..."), this, &TimelineDock::regionMask);
    // Patti'studio: use the same editable filters as the Effects browser.
    auto animationMenu = m_clipMenu->addMenu(tr("Animation"));
    auto addPreset = [this](QMenu *menu, QString title, QString id) {
        menu->addAction(title, this, [this, id]() {
            if (selection().size() != 1) {
                emit showStatusMessage(tr("Select one video clip first."));
                return;
            }
            const auto clip = selection().first();
            auto info = m_model.getClipInfo(clip.y(), clip.x());
            if (info && !isTrackLocked(clip.y()) && m_model.trackList().at(clip.y()).type == VideoTrackType)
                applyFilterAt(clip.y(), info->start, id);
        });
    };
    auto intro = animationMenu->addMenu(tr("In"));
    addPreset(intro, tr("Glide"), "pattistudioGlideIn");
    addPreset(intro, tr("Snap"), "pattistudioSnapIn");
    addPreset(intro, tr("Blur"), "pattistudioBlurIn");
    addPreset(intro, tr("Flash"), "pattistudioFlashIn");
    auto outro = animationMenu->addMenu(tr("Out"));
    addPreset(outro, tr("Glide"), "pattistudioGlideOut");
    addPreset(outro, tr("Snap"), "pattistudioSnapOut");
    addPreset(outro, tr("Blur"), "pattistudioBlurOut");
    addPreset(outro, tr("Flash"), "pattistudioFlashOut");
    addPreset(animationMenu->addMenu(tr("Loop")), tr("Beat Zoom"), "pattistudioBeatLoop");
    addPreset(m_clipMenu, tr("Green Screen Removal"), "pattiGreenRemoval");
    m_clipMenu->addSeparator();
    m_clipMenu->addAction(Actions["timelineEditStatCardAction"]);
    m_scoreLeft = m_clipMenu->addAction(tr("Left +1 at Playhead"), this, [this]() { scorePoint(false); });
    m_scoreRight = m_clipMenu->addAction(tr("Right +1 at Playhead"), this, [this]() { scorePoint(true); });
    m_scoreLeft->setVisible(false);
    m_scoreRight->setVisible(false);
    m_clipMenu->addAction(Actions["timelineReplaceAction"]);
    m_clipMenu->addAction(Actions["timelineFreezeFrameAction"]);
    m_clipMenu->addAction(Actions["timelineSpeedDurationAction"]);
    m_clipMenu->addAction(Actions["timelineApplyDefaultTransitionAction"]);
    m_clipMenu->addAction(Actions["timelineApplyCopiedFiltersAction"]);
    QMenu *moreMenu = m_clipMenu->addMenu(tr("More"));
    moreMenu->addAction(Actions["timelineNudgeForwardAction"]);
    moreMenu->addAction(Actions["timelineNudgeBackwardAction"]);
    moreMenu->addAction(Actions["timelineMergeWithNextAction"]);
    moreMenu->addAction(Actions["timelineAlignToReferenceAction"]);
    moreMenu->addAction(Actions["timelineUpdateThumbnailsAction"]);
    moreMenu->addAction(Actions["timelineRebuildAudioWaveformAction"]);
    moreMenu->addAction(Actions["timelineDetectScenesAction"]);
    moreMenu->addAction(Actions["timelineDetectSilenceAction"]);
    moreMenu->addAction(Actions["timelineDetectBlackAction"]);
    moreMenu->addAction(Actions["timelineMarkBeatsAction"]);
    m_clipMenu->addSeparator();
    m_clipMenu->addAction(Actions["timelinePropertiesAction"]);
    Actions.loadFromMenu(m_clipMenu);

    QVBoxLayout *vboxLayout = new QVBoxLayout();
    vboxLayout->setSpacing(0);
    vboxLayout->setContentsMargins(0, 0, 0, 0);

    DockToolBar *toolbar = new DockToolBar(tr("Timeline Controls"));
    QToolButton *menuButton = new QToolButton();
    menuButton->setIcon(
        QIcon::fromTheme("show-menu", QIcon(":/icons/oxygen/32x32/actions/show-menu.png")));
    menuButton->setToolTip(tr("Timeline Menu"));
    menuButton->setAutoRaise(true);
    menuButton->setPopupMode(QToolButton::QToolButton::InstantPopup);
    menuButton->setMenu(m_mainMenu);
    toolbar->addWidget(menuButton);
    toolbar->addSeparator();
    // Patti'studio: a short, editor-style toolbar. Everything removed from it
    // stays in the Timeline menu and keeps its keyboard shortcut.
    for (const auto key : {"timelineCutAction",
                           "timelineCopyAction",
                           "timelinePasteAction",
                           "timelineAppendAction",
                           "timelineLiftAction",
                           "timelineOverwriteAction",
                           "timelinePrevMarkerAction",
                           "timelineNextMarkerAction",
                           "timelineScrubDragAction",
                           "timelineRippleAllTracksAction",
                           "timelineRippleMarkersAction",
                           "timelineRecordAudioAction"}) {
        if (auto a = Actions[key])
            addAction(a);
    }
    toolbar->addAction(Actions["timelineSelectionToolAction"]);
    toolbar->addAction(Actions["timelineRazorToolAction"]);
    {
        // Patti'studio: the less used tools share one button with a menu
        // (MASTER_DESIGN: rare tools in an expandable menu). The button shows
        // the last tool picked from it.
        auto moreTools = new QToolButton(toolbar);
        auto moreMenu = new QMenu(moreTools);
        for (auto name : {"timelineRippleToolAction",
                          "timelineRollingToolAction",
                          "timelineSlipToolAction",
                          "timelineSlideToolAction",
                          "timelineTrackSelectToolAction",
                          "timelineHandToolAction",
                          "timelineZoomToolAction"}) {
            auto toolAction = Actions[name];
            addAction(toolAction); // keeps H / Z working while not on the button
            moreMenu->addAction(toolAction);
            connect(toolAction, &QAction::triggered, moreTools, [=]() {
                moreTools->setDefaultAction(toolAction);
            });
        }
        moreTools->setMenu(moreMenu);
        moreTools->setDefaultAction(Actions["timelineHandToolAction"]);
        moreTools->setPopupMode(QToolButton::MenuButtonPopup);
        toolbar->addWidget(moreTools);
    }
    toolbar->addSeparator();
    toolbar->addAction(Actions["timelineSplitAction"]);
    toolbar->addAction(Actions["timelineDeleteAction"]);
    toolbar->addSeparator();

    const auto action = Actions["timelineNewGenerator"];
    menuButton = new QToolButton();
    menuButton->setIcon(action->icon());
    menuButton->setToolTip(action->toolTip());
    menuButton->setAutoRaise(true);
    menuButton->setPopupMode(QToolButton::QToolButton::InstantPopup);
    menuButton->setMenu(action->menu());
    toolbar->addWidget(menuButton);
    connect(action, &QAction::triggered, this, [=]() {
        action->menu()->popup(menuButton->mapToGlobal(QPoint(0, menuButton->height())));
    });
    toolbar->addAction(Actions["timelineMarkerAction"]);
    auto toolbarSpacer = new QWidget;
    toolbarSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(toolbarSpacer);
    toolbar->addAction(Actions["timelineSnapAction"]);
    toolbar->addAction(Actions["timelineRippleAction"]);
    toolbar->addSeparator();
    toolbar->addAction(Actions["timelineZoomOutAction"]);
    QSlider *zoomSlider = new QSlider();
    zoomSlider->setOrientation(Qt::Horizontal);
    zoomSlider->setMaximumWidth(200);
    zoomSlider->setMinimum(0);
    zoomSlider->setMaximum(300);
    zoomSlider->setValue(100);
    zoomSlider->setTracking(false);
    connect(zoomSlider, &QSlider::valueChanged, this, [&](int value) {
        if (!isVisible() || !m_quickView.rootObject())
            return;
        emit setZoom(value / 100.0);
    });
    connect(&m_model, &MultitrackModel::scaleFactorChanged, zoomSlider, [=]() {
        double value = round(pow(m_model.scaleFactor() - 0.01, 1.0 / 3.0) * 100.0);
        zoomSlider->blockSignals(true);
        zoomSlider->setValue(value);
        zoomSlider->blockSignals(false);
    });
    toolbar->addWidget(zoomSlider);
    toolbar->addAction(Actions["timelineZoomInAction"]);
    toolbar->addAction(Actions["timelineZoomFitAction"]);
    vboxLayout->setMenuBar(toolbar);

    qmlRegisterType<MultitrackModel>("Shotcut.Models", 1, 0, "MultitrackModel");
    qmlRegisterType<MarkersModel>("Shotcut.Models", 1, 0, "MarkersModel");

    QDir importPath = QmlUtilities::qmlDir();
    importPath.cd("modules");
    m_quickView.engine()->addImportPath(importPath.path());
    m_quickView.engine()->addImageProvider(QStringLiteral("thumbnail"), new ThumbnailProvider);
    QmlUtilities::setCommonProperties(m_quickView.rootContext());
    m_quickView.rootContext()->setContextProperty("view", new QmlView(&m_quickView));
    m_quickView.rootContext()->setContextProperty("timeline", this);
    m_quickView.rootContext()->setContextProperty("multitrack", &m_model);
    m_quickView.rootContext()->setContextProperty("markers", &m_markersModel);
    m_quickView.rootContext()->setContextProperty("subtitlesModel", &m_subtitlesModel);
    m_quickView.rootContext()->setContextProperty("subtitlesSelectionModel",
                                                  &m_subtitlesSelectionModel);
    m_quickView.setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickView.setClearColor(palette().window().color());
    m_quickView.quickWindow()->setPersistentSceneGraph(false);
#ifndef Q_OS_MAC
    m_quickView.setAttribute(Qt::WA_AcceptTouchEvents);
#endif

    m_selectionSignalTimer.setSingleShot(true);
    m_selectionSignalTimer.setInterval(100);
    connect(&m_selectionSignalTimer, &QTimer::timeout, this, [&]() {
        emit selectionChanged();
        emitSelectedFromSelection();
    });

    connect(&m_quickView, &QQuickWidget::statusChanged, this, [&]() {
        if (m_quickView.status() == QQuickWidget::Ready) {
            connect(m_quickView.rootObject(), SIGNAL(clipClicked()), this, SIGNAL(clipClicked()));
            connect(m_quickView.rootObject(),
                    SIGNAL(timelineRightClicked()),
                    this,
                    SLOT(onTimelineRightClicked()));
            connect(m_quickView.rootObject(),
                    SIGNAL(clipRightClicked()),
                    this,
                    SLOT(onClipRightClicked()));
        }
    });

    connect(&m_model, &MultitrackModel::created, this, [&]() {
        connect(&m_model, &MultitrackModel::modified, this, &TimelineDock::clearSelectionIfInvalid);
        connect(&m_model, &MultitrackModel::appended, this, &TimelineDock::selectClip);
        connect(&m_model, &MultitrackModel::inserted, this, &TimelineDock::selectClip);
        connect(&m_model, &MultitrackModel::overWritten, this, &TimelineDock::selectClip);
        connect(&m_model, &MultitrackModel::rowsInserted, this, &TimelineDock::onRowsInserted);
        connect(&m_model, &MultitrackModel::rowsRemoved, this, &TimelineDock::onRowsRemoved);
        connect(&m_model, &MultitrackModel::rowsMoved, this, &TimelineDock::onRowsMoved);
        connect(&m_model,
                &MultitrackModel::bulkUpdateFinished,
                this,
                &TimelineDock::onBulkUpdateFinished);
        connect(&m_model,
                &MultitrackModel::noMoreEmptyTracks,
                this,
                &TimelineDock::onNoMoreEmptyTracks,
                Qt::QueuedConnection);
        reloadTimelineModels();
    });

    connect(&m_model, &MultitrackModel::aboutToClose, this, [&]() {
        setSelection();
        disconnect(&m_model,
                   &MultitrackModel::modified,
                   this,
                   &TimelineDock::clearSelectionIfInvalid);
        disconnect(&m_model, &MultitrackModel::appended, this, &TimelineDock::selectClip);
        disconnect(&m_model, &MultitrackModel::inserted, this, &TimelineDock::selectClip);
        disconnect(&m_model, &MultitrackModel::overWritten, this, &TimelineDock::selectClip);
        disconnect(&m_model, &MultitrackModel::rowsInserted, this, &TimelineDock::onRowsInserted);
        disconnect(&m_model, &MultitrackModel::rowsRemoved, this, &TimelineDock::onRowsRemoved);
        disconnect(&m_model, &MultitrackModel::rowsMoved, this, &TimelineDock::onRowsMoved);
        disconnect(&m_model,
                   &MultitrackModel::bulkUpdateFinished,
                   this,
                   &TimelineDock::onBulkUpdateFinished);
        disconnect(&m_model,
                   &MultitrackModel::noMoreEmptyTracks,
                   this,
                   &TimelineDock::onNoMoreEmptyTracks);
    });

    connect(&m_model, &MultitrackModel::closed, this, [&]() {
        onMultitrackClosed();
        reloadTimelineModels();
    });

    vboxLayout->addWidget(&m_quickView);

    connect(this,
            SIGNAL(clipMoved(int, int, int, int, bool)),
            SLOT(onClipMoved(int, int, int, int, bool)),
            Qt::QueuedConnection);
    connect(this,
            SIGNAL(transitionAdded(int, int, int, bool)),
            SLOT(onTransitionAdded(int, int, int, bool)),
            Qt::QueuedConnection);
    connect(MLT.videoWidget(),
            SIGNAL(frameDisplayed(const SharedFrame &)),
            this,
            SLOT(onShowFrame(const SharedFrame &)));
    connect(this, SIGNAL(topLevelChanged(bool)), this, SLOT(onTopLevelChanged(bool)));
    connect(this, SIGNAL(warnTrackLocked(int)), SLOT(onWarnTrackLocked()));
    connect(&m_markersModel, SIGNAL(rangesChanged()), this, SIGNAL(markerRangesChanged()));

    connect(this, &QDockWidget::visibilityChanged, this, [&](bool visible) {
        if (visible) {
            // Workaround for QML items going blank when moving the dock
            // Emit some signals to trigger some QML items to redraw
            emit m_model.scaleFactorChanged();
            emit currentTrackChanged();
            emit selectionChanged();
            emit m_subtitlesSelectionModel.selectedTrackModelIndexChanged(
                m_subtitlesSelectionModel.selectedTrackModelIndex());
            emit m_subtitlesSelectionModel.selectedItemsChanged();
        }
    });

    QWidget *dockContentsWidget = new QWidget();
    dockContentsWidget->setLayout(vboxLayout);
    QDockWidget::setWidget(dockContentsWidget);
    LOG_DEBUG() << "end";
}

TimelineDock::~TimelineDock() {}

void TimelineDock::setupActions()
{
    QIcon icon;
    QAction *action;

    action = new QAction(tr("Add Audio Track"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_U));
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        addAudioTrack();
    });
    Actions.add("timelineAddAudioTrackAction", action);

    action = new QAction(tr("Add Video Track"), this);
    // Patti'studio: Ctrl+I is Import (Premiere); no default key.
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        addVideoTrack();
    });
    Actions.add("timelineAddVideoTrackAction", action);

    // Patti'studio TIMELINE-004: video tracks tagged by kind, with their own color.
    action = new QAction(tr("Add Graphics Track"), this);
    action->setToolTip(tr("Add a video track for titles, stickers and overlays"));
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        addKindTrack("graphics");
    });
    Actions.add("timelineAddGraphicsTrackAction", action);

    action = new QAction(tr("Add Effects Track"), this);
    action->setToolTip(tr("Add a track for adjustment clips: their effects apply to all tracks below"));
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        addKindTrack("effects");
    });
    Actions.add("timelineAddEffectsTrackAction", action);

    action = new QAction(tr("Insert Track"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_I));
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        insertTrack();
    });
    Actions.add("timelineInsertTrackAction", action);

    action = new QAction(tr("Remove Track"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_U));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        removeTrack();
    });
    Actions.add("timelineRemoveTrackAction", action);

    action = new QAction(tr("Move Track Up"), this);
    action->setShortcut(QKeySequence(Qt::SHIFT | Qt::ALT | Qt::Key_Up));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        moveTrackUp();
    });
    Actions.add("timelineMoveTrackUpAction", action);

    action = new QAction(tr("Move Track Down"), this);
    action->setShortcut(QKeySequence(Qt::SHIFT | Qt::ALT | Qt::Key_Down));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        moveTrackDown();
    });
    Actions.add("timelineMoveTrackDownAction", action);

    action = new QAction(tr("Show/Hide Selected Track"), this);
#ifdef Q_OS_MAC
    // macOS uses Cmd+H to hide an app and Ctrl+H is intercepted at the OS level,
    // so use shift+H.
    action->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_H));
#else
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_H));
#endif
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        toggleTrackHidden(currentTrack());
    });
    Actions.add("timelineToggleTrackHiddenAction", action);

    action = new QAction(tr("Show/Hide Other Tracks"), this);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        toggleOtherTracksHidden(currentTrack());
    });
    Actions.add("timelineToggleOtherTracksHiddenAction", action);

    action = new QAction(tr("Lock/Unlock Selected Track"), this);
    // Patti'studio: Ctrl+L is Link/Unlink (Premiere); no default key.
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        setTrackLock(currentTrack(), !isTrackLocked(currentTrack()));
    });
    Actions.add("timelineToggleTrackLockedAction", action);

    action = new QAction(tr("Mute/Unmute Selected Track"), this);
#ifdef Q_OS_MAC
    // macOS uses Cmd+M to minimize an app.
    // Patti'studio: Ctrl+M is Export Media (Premiere); no default key.
#else
    // Patti'studio: Ctrl+M is Export Media (Premiere); no default key.
#endif
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        toggleTrackMute(currentTrack());
    });
    Actions.add("timelineToggleTrackMuteAction", action);

    action = new QAction(tr("Mute/Unmute Other Tracks"), this);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        toggleOtherTracksMute(currentTrack());
    });
    Actions.add("timelineToggleOtherTracksMuteAction", action);

    action = new QAction(tr("Blend/Unblend Selected Track"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_B));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        int trackIndex = currentTrack();
        if (trackIndex != model()->bottomVideoTrackIndex()) {
            bool isComposite = model()
                                   ->data(model()->index(trackIndex),
                                          MultitrackModel::IsCompositeRole)
                                   .toBool();
            setTrackComposite(trackIndex, !isComposite);
        }
    });
    Actions.add("timelineToggleTrackBlendingAction", action);

    action = new QAction(tr("Make Tracks Shorter"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Minus));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        m_model.setTrackHeight(std::max(10, m_model.trackHeight() - 20));
    });
    Actions.add("timelineTracksShorterAction", action);

    action = new QAction(tr("Make Tracks Taller"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Plus));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        m_model.setTrackHeight(m_model.trackHeight() + 20);
    });
    Actions.add("timelineTracksTallerAction", action);

    action = new QAction(tr("Reset Track Height"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Equal));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        m_model.setTrackHeight(38); // Patti'studio default: 76 px rows, V1 and A1 both visible
    });
    Actions.add("timelineResetTrackHeightAction", action);

    action = new QAction(tr("Select All"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_A));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        selectAll();
    });
    Actions.add("timelineSelectAllAction", action);

    action = new QAction(tr("Select All On Current Track"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_A));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        selectAllOnCurrentTrack();
    });
    Actions.add("timelineSelectAllOnTrackAction", action);

    action = new QAction(tr("Select None"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        setSelection();
        model()->reload();
    });
    Actions.add("timelineSelectNoneAction", action);

    action = new QAction(tr("Select Next Clip"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Down));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        if (selection().isEmpty()) {
            selectClipUnderPlayhead();
        } else if (selection().size() == 1) {
            int newIndex = selection().first().x() + 1;
            if (newIndex < clipCount(-1))
                setSelection(QList<QPoint>() << QPoint(newIndex, selection().first().y()));
        }
    });
    Actions.add("timelineSelectNextClipAction", action);

    action = new QAction(tr("Select Previous Clip"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Up));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        if (selection().isEmpty()) {
            selectClipUnderPlayhead();
        } else if (selection().size() == 1) {
            int newIndex = selection().first().x() - 1;
            if (newIndex >= 0)
                setSelection(QList<QPoint>() << QPoint(newIndex, selection().first().y()));
        }
    });
    Actions.add("timelineSelectPrevClipAction", action);

    action = new QAction(tr("Select Clip Above"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Up));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        if (selection().isEmpty()) {
            selectClipUnderPlayhead();
            return;
        }
        int newClipIndex = -1;
        int trackIndex = currentTrack() - 1;
        if (trackIndex > -1) {
            int navigationPosition = centerOfClip(selection().first().y(), selection().first().x());
            newClipIndex = clipIndexAtPosition(trackIndex, navigationPosition);
        }
        incrementCurrentTrack(-1);
        if (newClipIndex >= 0) {
            newClipIndex = qMin(newClipIndex, clipCount(trackIndex) - 1);
            setSelection(QList<QPoint>() << QPoint(newClipIndex, trackIndex));
        }
    });
    Actions.add("timelineSelectClipAboveAction", action);

    action = new QAction(tr("Select Clip Below"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_Down));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        if (selection().isEmpty()) {
            selectClipUnderPlayhead();
            return;
        }
        int newClipIndex = -1;
        int trackIndex = currentTrack() + 1;
        if (trackIndex < model()->trackList().count()) {
            int navigationPosition = centerOfClip(selection().first().y(), selection().first().x());
            newClipIndex = clipIndexAtPosition(trackIndex, navigationPosition);
        }
        incrementCurrentTrack(1);
        if (newClipIndex >= 0) {
            newClipIndex = qMin(newClipIndex, clipCount(trackIndex) - 1);
            setSelection(QList<QPoint>() << QPoint(newClipIndex, trackIndex));
        }
    });
    Actions.add("timelineSelectClipBelowAction", action);

    action = new QAction(tr("Set Current Track Above"), this);
    // Patti'studio: Up / Down go to the previous / next edit (Premiere); no default key.
    action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        incrementCurrentTrack(-1);
    });
    m_quickView.addAction(action);
    Actions.add("timelineCurrentTrackAboveAction", action);

    action = new QAction(tr("Set Current Track Below"), this);
    // Patti'studio: Up / Down go to the previous / next edit (Premiere); no default key.
    action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        incrementCurrentTrack(1);
    });
    m_quickView.addAction(action);
    Actions.add("timelineCurrentTrackBelowAction", action);

    action = new QAction(tr("Select Clip Under Playhead"), this);
    QList<QKeySequence> clipUnderPlayheadShortcuts;
    clipUnderPlayheadShortcuts << QKeySequence(Qt::Key_D); // Patti'studio: Premiere
    clipUnderPlayheadShortcuts << QKeySequence(Qt::CTRL | Qt::Key_Space);
#ifdef Q_OS_MAC
    // Spotlight defaults to Cmd+Space, so also accept Ctrl+Space.
    clipUnderPlayheadShortcuts << QKeySequence(Qt::META | Qt::Key_Space);
#endif
    action->setShortcuts(clipUnderPlayheadShortcuts);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid() || !isVisible())
            return;
        selectClipUnderPlayhead();
    });
    Actions.add("timelineSelectClipUnderPlayheadAction", action);

    action = new QAction(tr("Cu&t"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_X));
    action->setWhatsThis("https://forum.shotcut.org/t/cut-copy-and-paste-editing/12981/1");
    icon = QIcon::fromTheme("edit-cut", QIcon(":/icons/oxygen/32x32/actions/edit-cut.png"));
    action->setIcon(icon);
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        removeSelection(true);
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = m_selection.selectedClips.length() > 0;
        if (enabled && !selection().isEmpty()) {
            int trackIndex = selection().first().y();
            int clipIndex = selection().first().x();
            enabled = !isBlank(trackIndex, clipIndex) && !isTransition(trackIndex, clipIndex);
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineCutAction", action);

    action = new QAction(tr("&Copy"), this);
    QList<QKeySequence> copyShortcuts;
    copyShortcuts << QKeySequence(Qt::CTRL | Qt::Key_C);
    action->setShortcuts(copyShortcuts);
    action->setWhatsThis("https://forum.shotcut.org/t/cut-copy-and-paste-editing/12981/1");
    icon = QIcon::fromTheme("edit-copy", QIcon(":/icons/oxygen/32x32/actions/edit-copy.png"));
    action->setIcon(icon);
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        if (selection().isEmpty()) {
            copy(-1, -1);
        } else {
            auto &selected = selection().first();
            copy(selected.y(), selected.x());
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = m_selection.selectedClips.length() > 0;
        if (enabled && !selection().isEmpty()) {
            int trackIndex = selection().first().y();
            int clipIndex = selection().first().x();
            enabled = !isBlank(trackIndex, clipIndex) && !isTransition(trackIndex, clipIndex);
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineCopyAction", action);

    action = new QAction(tr("&Paste"), this);
    QList<QKeySequence> pasteShortcuts;
    pasteShortcuts << QKeySequence(Qt::CTRL | Qt::Key_V);
    action->setShortcuts(pasteShortcuts);
    action->setWhatsThis("https://forum.shotcut.org/t/cut-copy-and-paste-editing/12981/1");
    icon = QIcon::fromTheme("edit-paste", QIcon(":/icons/oxygen/32x32/actions/edit-paste.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        insert(-1);
    });
    Actions.add("timelinePasteAction", action);

    action = new QAction(tr("Nudge Forward"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
    action->setEnabled(false);
    action->setWhatsThis("https://forum.shotcut.org/t/nudge-tool/43158/1");
    connect(action, &QAction::triggered, this, [&]() {
        auto selectedClips = selection();
        if (selectedClips.size() == 1) {
            int trackIndex = selectedClips.first().y();
            int clipIndex = selectedClips.first().x();
            bool valid = clipIndex > 0 && !isTransition(trackIndex, clipIndex)
                         && !isBlank(trackIndex, clipIndex);
            if (valid && !Settings.timelineRipple()) {
                valid = (clipIndex == clipCount(trackIndex) - 1)
                        || isBlank(trackIndex, clipIndex + 1);
            }
            if (!valid) {
                emit showStatusMessage(tr("Nudge Forward is not available"));
                return;
            }
            auto clipInfo = m_model.getClipInfo(trackIndex, clipIndex);
            moveClip(trackIndex,
                     trackIndex,
                     clipIndex,
                     clipInfo->start + 1,
                     Settings.timelineRipple());
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        auto selectedClips = selection();
        bool enabled = selectedClips.size() == 1;
        if (enabled) {
            enabled = !isBlank(selectedClips.first().y(), selectedClips.first().x())
                      && !isTransition(selectedClips.first().y(), selectedClips.first().x());
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineNudgeForwardAction", action);

    action = new QAction(tr("Nudge Backward"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
    action->setEnabled(false);
    action->setWhatsThis("https://forum.shotcut.org/t/nudge-tool/43158/1");
    connect(action, &QAction::triggered, this, [&]() {
        auto selectedClips = selection();
        if (selectedClips.size() == 1) {
            int trackIndex = selectedClips.first().y();
            int clipIndex = selectedClips.first().x();
            if (clipIndex <= 0 || isTransition(trackIndex, clipIndex)
                || isBlank(trackIndex, clipIndex) || !isBlank(trackIndex, clipIndex - 1)) {
                emit showStatusMessage(tr("Nudge Backward is not available"));
                return;
            }
            auto clipInfo = m_model.getClipInfo(trackIndex, clipIndex);
            moveClip(trackIndex,
                     trackIndex,
                     clipIndex,
                     clipInfo->start - 1,
                     Settings.timelineRipple());
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        auto selectedClips = selection();
        bool enabled = selectedClips.size() == 1;
        if (enabled) {
            enabled = !isBlank(selectedClips.first().y(), selectedClips.first().x())
                      && !isTransition(selectedClips.first().y(), selectedClips.first().x());
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineNudgeBackwardAction", action);

    action = new QAction(tr("Append"), this);
    // Patti'studio: A is the Track Select Forward Tool (Premiere); Append keeps the menu.
    icon = QIcon::fromTheme("list-add", QIcon(":/icons/oxygen/32x32/actions/list-add.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        show();
        raise();
        append(currentTrack());
    });
    Actions.add("timelineAppendAction", action);

    action = new QAction(tr("Ripple Delete"), this);
    QList<QKeySequence> deleteShortcuts;
    deleteShortcuts << QKeySequence(Qt::Key_Apostrophe); // Patti'studio: Extract (Premiere)
    deleteShortcuts << QKeySequence(Qt::SHIFT | Qt::Key_Backspace);
    deleteShortcuts << QKeySequence(Qt::SHIFT | Qt::Key_Delete);
    action->setShortcuts(deleteShortcuts);
    icon = QIcon::fromTheme("list-remove", QIcon(":/icons/oxygen/32x32/actions/list-remove.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        removeSelection();
    });
    Actions.add("timelineDeleteAction", action);

    action = new QAction(tr("Lift"), this);
    // Patti'studio: ";" is Lift in Premiere. Delete / Backspace (Clear) also
    // lift in the timeline; Z is the Zoom Tool.
    action->setShortcut(QKeySequence(Qt::Key_Semicolon));
    icon = QIcon::fromTheme("lift", QIcon(":/icons/oxygen/32x32/actions/lift.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        liftSelection();
    });
    Actions.add("timelineLiftAction", action);
    action = new QAction(action->text(), this);
    QList<QKeySequence> liftShortcuts;
    liftShortcuts << QKeySequence(Qt::Key_Backspace);
    liftShortcuts << QKeySequence(Qt::Key_Delete);
    action->setShortcuts(liftShortcuts);
    action->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    addAction(action);
    connect(action, &QAction::triggered, Actions["timelineLiftAction"], &QAction::trigger);

    action = new QAction(tr("Overwrite"), this);
    // Patti'studio: Premiere default key ("." = Overwrite; B is the Ripple Edit Tool).
    action->setShortcut(QKeySequence(Qt::Key_Period));
    icon = QIcon::fromTheme("overwrite", QIcon(":/icons/oxygen/32x32/actions/overwrite.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        overwrite(currentTrack());
    });
    Actions.add("timelineOverwriteAction", action);

    action = new QAction(tr("Split At Playhead"), this);
    // Patti'studio: Premiere-style Ctrl+K first, upstream S kept (docs/design/KEYBINDINGS.md).
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K)); // S is Snap (Premiere)
    icon = QIcon::fromTheme("slice", QIcon(":/icons/oxygen/32x32/actions/slice.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        int clipIndex = -1;
        int trackIndex = -1;
        std::vector<int> tracks;
        std::vector<int> clips;
        // First check if any clips are selected under the playhead
        QList<QPoint> selected = selection();
        if (selected.size() > 0) {
            for (auto c : selected) {
                clipIndex = c.x();
                trackIndex = c.y();
                if (isTrackLocked(trackIndex)) {
                    emit warnTrackLocked(trackIndex);
                    continue;
                }
                if (clipIndexAtPlayhead(trackIndex) == clipIndex && !isBlank(trackIndex, clipIndex)
                    && !isTransition(trackIndex, clipIndex)) {
                    auto info = m_model.getClipInfo(trackIndex, clipIndex);
                    if (info && m_position > info->start
                        && m_position < info->start + info->frame_count) {
                        tracks.push_back(trackIndex);
                        clips.push_back(clipIndex);
                    }
                }
            }
        }
        // Next, choose a clip based on current track
        if (tracks.size() == 0) {
            clipIndex = -1;
            trackIndex = currentTrack();
            chooseClipAtPosition(m_position, trackIndex, clipIndex);
            if (trackIndex < 0 || clipIndex < 0) {
                return;
            } else if (isTrackLocked(trackIndex)) {
                emit warnTrackLocked(trackIndex);
                return;
            } else if (isBlank(trackIndex, clipIndex)) {
                return;
            } else if (isTransition(trackIndex, clipIndex)) {
                emit showStatusMessage(tr("You cannot split a transition."));
                return;
            }
            auto info = m_model.getClipInfo(trackIndex, clipIndex);
            if (info && m_position > info->start && m_position < info->start + info->frame_count) {
                setCurrentTrack(trackIndex);
                tracks.push_back(trackIndex);
                clips.push_back(clipIndex);
            }
        }
        if (tracks.size() > 0) {
            setSelection(); // Avoid filter views becoming out of sync
            MAIN.undoStack()->push(new Timeline::SplitCommand(m_model, tracks, clips, m_position));
        }
    });
    Actions.add("timelineSplitAction", action);

    action = new QAction(tr("Split All Tracks At Playhead"), this);
    // Patti'studio: Premiere-style Ctrl+Shift+K, upstream Shift+S kept.
    action->setShortcuts(
        {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_K)});
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        std::vector<int> tracks;
        std::vector<int> clips;
        for (int trackIndex = 0; trackIndex < m_model.rowCount(); trackIndex++) {
            int clipIndex = clipIndexAtPosition(trackIndex, m_position);
            if (clipIndex < 0 || isBlank(trackIndex, clipIndex)) {
                continue;
            }
            if (isTrackLocked(trackIndex)) {
                continue;
            }
            if (isTransition(trackIndex, clipIndex)) {
                emit showStatusMessage(tr("You cannot split a transition."));
                continue;
            }
            auto info = m_model.getClipInfo(trackIndex, clipIndex);
            if (info && m_position > info->start && m_position < info->start + info->frame_count) {
                tracks.push_back(trackIndex);
                clips.push_back(clipIndex);
            }
        }
        if (tracks.size() > 0) {
            setSelection(); // Avoid filter views becoming out of sync
            MAIN.undoStack()->push(new Timeline::SplitCommand(m_model, tracks, clips, m_position));
        }
    });
    Actions.add("timelineSplitAllTracksAction", action);

    action = new QAction(tr("Replace"), this);
    action->setShortcut(QKeySequence(Qt::Key_R));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        if (MLT.isClip() || selection().isEmpty()) {
            replace(-1, -1);
        } else {
            auto &selected = selection().first();
            replace(selected.y(), selected.x());
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        action->setEnabled(m_selection.selectedClips.length() > 0);
    });
    Actions.add("timelineReplaceAction", action);

    // Patti'studio: open the editor of a stat card clip.
    action = new QAction(tr("Edit Stat Card..."), this);
    connect(action, &QAction::triggered, this, [this]() {
        if (!m_selection.selectedClips.isEmpty()) {
            const QPoint selected = m_selection.selectedClips.first();
            editStatCard(selected.y(), selected.x());
        }
    });
    Actions.add("timelineEditStatCardAction", action);

    action = new QAction(tr("Create/Edit Marker"), this);
    action->setShortcut(QKeySequence(Qt::Key_M));
    action->setWhatsThis("https://forum.shotcut.org/t/timeline-markers/30535/1");
    icon = QIcon::fromTheme("marker", QIcon(":/icons/oxygen/32x32/actions/marker.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        createOrEditMarker();
    });
    Actions.add("timelineMarkerAction", action);

    action = new QAction(tr("Previous Marker"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_M));
    action->setWhatsThis("https://forum.shotcut.org/t/timeline-markers/30535/1");
    icon = QIcon::fromTheme("format-indent-less",
                            QIcon(":/icons/oxygen/32x32/actions/format-indent-less.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        seekPrevMarker();
    });
    Actions.add("timelinePrevMarkerAction", action);

    action = new QAction(tr("Next Marker"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_M));
    action->setWhatsThis("https://forum.shotcut.org/t/timeline-markers/30535/1");
    icon = QIcon::fromTheme("format-indent-more",
                            QIcon(":/icons/oxygen/32x32/actions/format-indent-more.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        seekNextMarker();
    });
    Actions.add("timelineNextMarkerAction", action);

    action = new QAction(tr("Delete Marker"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_M));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        deleteMarker();
    });
    Actions.add("timelineDeleteMarkerAction", action);

    action = new QAction(tr("Cycle Marker Color"), this);
    // Patti'studio: Ctrl+Alt+M is Clear Marker (Premiere); no default key.
    connect(action, &QAction::triggered, this, [&]() {
        int markerIndex = m_markersModel.markerIndexForPosition(m_position);
        if (markerIndex >= 0) {
            auto marker = m_markersModel.getMarker(markerIndex);
            auto allColors = m_markersModel.allColors();
            int colorIndex = allColors.indexOf(marker.color);
            if (colorIndex >= 0) {
                colorIndex = (colorIndex + 1) % allColors.size();
                m_markersModel.setColor(markerIndex, allColors[colorIndex]);
            }
        }
    });
    Actions.add("timelineCycleMarkerColorAction", action);

    // Patti'studio: one key per marker meaning, so footage can be tagged while it plays.
    struct ColorMarker
    {
        const char *key;
        const char *label;
        const char *name;
        const char *color;
        Qt::Key shortcut;
    };
    static const ColorMarker colorMarkers[] = {
        {"timelineRedMarkerAction", QT_TR_NOOP("Add Highlight Marker (Red)"), "Highlight", "#e53935", Qt::Key_1},
        {"timelineYellowMarkerAction", QT_TR_NOOP("Add Skill Marker (Yellow)"), "Skill", "#fdd835", Qt::Key_2},
        {"timelineBlueMarkerAction", QT_TR_NOOP("Add Comment Marker (Blue)"), "Comment", "#1e88e5", Qt::Key_3},
        {"timelineGreenMarkerAction", QT_TR_NOOP("Add Match Start Marker (Green)"), "Match", "#43a047", Qt::Key_4},
    };
    for (const auto &cm : colorMarkers) {
        action = new QAction(tr(cm.label), this);
        action->setShortcut(QKeySequence(cm.shortcut));
        QPixmap swatch(16, 16);
        swatch.fill(QColor(cm.color));
        action->setIcon(QIcon(swatch));
        const QString name = QString::fromLatin1(cm.name);
        const QColor color(QString::fromLatin1(cm.color));
        connect(action, &QAction::triggered, this, [this, name, color]() {
            if (!isMultitrackValid())
                return;
            createColorMarker(name, color);
        });
        Actions.add(cm.key, action);
    }

    action = new QAction(tr("Create Marker Around Selected Clip"), this);
    action->setShortcut(QKeySequence(Qt::ALT | Qt::Key_M));
    connect(action, &QAction::triggered, this, [&]() {
        if (!isMultitrackValid())
            return;
        show();
        raise();
        createOrEditSelectionMarker();
    });
    Actions.add("timelineMarkSelectedClipAction", action);

    // Patti'studio (TOOLS-002): suggest-only detection. FFmpeg looks at the
    // selected clip's source and the results become markers; nothing is cut.
    action = new QAction(tr("Detect Scene Changes"), this);
    action->setToolTip(tr("Add a marker at every scene change in the selected clip"));
    connect(action, &QAction::triggered, this, [&]() { detectInSelectedClip(0); });
    Actions.add("timelineDetectScenesAction", action);

    action = new QAction(tr("Detect Silence"), this);
    action->setToolTip(tr("Add a range marker over every silent part of the selected clip"));
    connect(action, &QAction::triggered, this, [&]() { detectInSelectedClip(1); });
    Actions.add("timelineDetectSilenceAction", action);

    action = new QAction(tr("Detect Black Frames"), this);
    action->setToolTip(tr("Add a range marker over every black part of the selected clip"));
    connect(action, &QAction::triggered, this, [&]() { detectInSelectedClip(2); });
    Actions.add("timelineDetectBlackAction", action);

    // Patti'studio: beat sync. Markers on the beats of the music under the
    // selected clip, then one command to cut the clip on them.
    action = new QAction(tr("Mark Beats"), this);
    action->setToolTip(tr("Find the beat of the music under the selected clip and add a marker on every beat"));
    connect(action, &QAction::triggered, this, [this]() { markBeatsInSelectedClip(); });
    Actions.add("timelineMarkBeatsAction", action);

    // Patti'studio (Empatti brief): the markers as a YouTube description
    // chapter list, ready to paste.
    action = new QAction(tr("Copy YouTube Chapters"), this);
    action->setToolTip(tr("Copy the markers as a YouTube chapter list (00:00 Title) for the video description"));
    connect(action, &QAction::triggered, this, [this]() {
        QList<YouTubeChapters::Chapter> chapters;
        for (const auto &m : m_markersModel.getMarkers())
            chapters.append({m.start, m.text});
        if (chapters.isEmpty()) {
            emit showStatusMessage(tr("Add markers at the start of each chapter first (M)."));
            return;
        }
        QStringList warnings;
        const int length = m_model.tractor() ? m_model.tractor()->get_length() : 0;
        const QString text = YouTubeChapters::format(chapters, MLT.profile().fps(), length, &warnings);
        QGuiApplication::clipboard()->setText(text);
        LOG_INFO() << "copied YouTube chapters" << chapters.size();
        emit showStatusMessage(warnings.isEmpty()
                                   ? tr("Copied %n YouTube chapter(s).", nullptr, text.count('\n'))
                                   : tr("Copied. Note: %1").arg(warnings.join(' ')));
    });
    Actions.add("timelineCopyYouTubeChaptersAction", action);

    // Patti'studio (2026 trend research: hits on the beat): the last used
    // hit effect or sound again on every marker inside the selected clip.
    action = new QAction(tr("Repeat Last Effect on Every Marker"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_E));
    action->setToolTip(tr("Add the last used hit effect or sound on every marker inside the "
                          "selected clip, for example on the beats from Mark Beats"));
    connect(action, &QAction::triggered, this, &TimelineDock::repeatLastEffectOnMarkersRequested);
    Actions.add("timelineRepeatEffectOnMarkersAction", action);

    action = new QAction(tr("Split at Markers"), this);
    action->setToolTip(tr("Cut the selected clip at every marker inside it (for example on the beats)"));
    connect(action, &QAction::triggered, this, [this]() { splitSelectedClipAtMarkers(); });
    Actions.add("timelineSplitAtMarkersAction", action);

    // Patti'studio: Premiere's "Apply Default Transition". A dissolve is
    // placed on the cut nearest the playhead on the current track.
    action = new QAction(tr("Apply Default Transition"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));
    action->setToolTip(tr("Add a dissolve on the cut nearest the playhead"));
    connect(action, &QAction::triggered, this, [this]() { applyDefaultTransition(); });
    Actions.add("timelineApplyDefaultTransitionAction", action);

    action = new QAction(tr("Rectangle Selection"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineRectangleSelect());
    action->setWhatsThis("https://forum.shotcut.org/t/rectangle-selection/42202/1");
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineRectangleSelect(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineRectangleSelectChanged, action, [=]() {
        action->setChecked(Settings.timelineRectangleSelect());
    });
    Actions.add("timelineRectangleSelectAction", action);

    action = new QAction(tr("Adjust Clip Gain/Volume"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineAdjustGain());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineAdjustGain(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineAdjustGainChanged, action, [=]() {
        action->setChecked(Settings.timelineAdjustGain());
    });
    Actions.add("timelineAdjustGainAction", action);

    action = new QAction(tr("Automatically Add Tracks"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineAutoAddTracks());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineAutoAddTracks(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineAutoAddTracksChanged, action, [=]() {
        action->setChecked(Settings.timelineAutoAddTracks());
    });
    Actions.add("timelineAutoAddTracksAction", action);

    action = new QAction(tr("Create Transitions on Overlap"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineAllowTransitions());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineAllowTransitions(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineAllowTransitionsChanged, action, [=]() {
        action->setChecked(Settings.timelineAllowTransitions());
    });
    Actions.add("timelineAllowTransitionsAction", action);

    action = new QAction(tr("Snap"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcut(QKeySequence(Qt::Key_S));
    icon = QIcon::fromTheme("snap", QIcon(":/icons/oxygen/32x32/actions/snap.png"));
    action->setIcon(icon);
    action->setCheckable(true);
    action->setChecked(Settings.timelineSnap());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineSnap(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineSnapChanged, action, [=]() {
        action->setChecked(Settings.timelineSnap());
    });
    Actions.add("timelineSnapAction", action);

    // Patti'studio: Premiere tools. V = Selection, C = Razor (click a clip to cut it).
    auto toolGroup = new QActionGroup(this);
    action = new QAction(tr("Selection Tool"), this);
    action->setToolTip(tr("Selection Tool: select, move and trim clips"));
    action->setShortcut(QKeySequence(Qt::Key_V));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-select",
                                     QIcon(":/icons/oxygen/32x32/actions/edit-select.png")));
    action->setCheckable(true);
    action->setChecked(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(SelectionTool); });
    Actions.add("timelineSelectionToolAction", action);
    auto selectionTool = action;

    action = new QAction(tr("Razor Tool"), this);
    action->setToolTip(tr("Razor Tool: click a clip to cut it at that point"));
    action->setShortcut(QKeySequence(Qt::Key_C));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-razor",
                                     QIcon(":/icons/oxygen/32x32/actions/edit-cut.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(RazorTool); });
    auto razorTool = action;
    Actions.add("timelineRazorToolAction", action);

    action = new QAction(tr("Hand Tool"), this);
    action->setToolTip(tr("Hand Tool: drag to scroll the timeline"));
    action->setShortcut(QKeySequence(Qt::Key_H));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-hand",
                                     QIcon(":/icons/oxygen/32x32/actions/transform-move.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(HandTool); });
    auto handTool = action;
    Actions.add("timelineHandToolAction", action);

    action = new QAction(tr("Zoom Tool"), this);
    action->setToolTip(tr("Zoom Tool: click to zoom in, Alt+click to zoom out"));
    action->setShortcut(QKeySequence(Qt::Key_Z));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-zoom",
                                     QIcon(":/icons/oxygen/32x32/actions/zoom-in.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(ZoomTool); });
    auto zoomTool = action;
    Actions.add("timelineZoomToolAction", action);

    action = new QAction(tr("Track Select Forward Tool"), this);
    action->setToolTip(
        tr("Track Select Forward Tool: click to select all clips from there to the end; Shift+click for one track"));
    action->setShortcut(QKeySequence(Qt::Key_A));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-track-select",
                                     QIcon(":/icons/oxygen/32x32/actions/go-next.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(TrackSelectTool); });
    auto trackSelectTool = action;
    Actions.add("timelineTrackSelectToolAction", action);

    action = new QAction(tr("Ripple Edit Tool"), this);
    action->setToolTip(tr("Ripple Edit Tool: trim a clip edge and move the later clips with it"));
    action->setShortcut(QKeySequence(Qt::Key_B));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-ripple",
                                     QIcon(":/icons/oxygen/32x32/actions/ripple-all.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(RippleTool); });
    auto rippleTool = action;
    Actions.add("timelineRippleToolAction", action);

    action = new QAction(tr("Rolling Edit Tool"), this);
    action->setToolTip(tr("Rolling Edit Tool: move a cut between two clips without changing the length"));
    action->setShortcut(QKeySequence(Qt::Key_N));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-rolling",
                                     QIcon(":/icons/oxygen/32x32/actions/ripple-all.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(RollingTool); });
    auto rollingTool = action;
    Actions.add("timelineRollingToolAction", action);

    action = new QAction(tr("Slip Tool"), this);
    action->setToolTip(tr("Slip Tool: drag a clip to change its source in and out points; it stays in place"));
    action->setShortcut(QKeySequence(Qt::Key_Y));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-slip",
                                     QIcon(":/icons/oxygen/32x32/actions/ripple-all.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(SlipTool); });
    auto slipTool = action;
    Actions.add("timelineSlipToolAction", action);

    action = new QAction(tr("Slide Tool"), this);
    action->setToolTip(tr("Slide Tool: move a clip between its neighbours; they trim to fit"));
    action->setShortcut(QKeySequence(Qt::Key_U));
    action->setIcon(QIcon::fromTheme("pattistudio-tool-slide",
                                     QIcon(":/icons/oxygen/32x32/actions/ripple-all.png")));
    action->setCheckable(true);
    action->setActionGroup(toolGroup);
    connect(action, &QAction::triggered, this, [this]() { setToolMode(SlideTool); });
    auto slideTool = action;
    Actions.add("timelineSlideToolAction", action);

    connect(this, &TimelineDock::toolModeChanged, this, [=](int mode) {
        selectionTool->setChecked(mode == SelectionTool);
        razorTool->setChecked(mode == RazorTool);
        handTool->setChecked(mode == HandTool);
        zoomTool->setChecked(mode == ZoomTool);
        trackSelectTool->setChecked(mode == TrackSelectTool);
        rippleTool->setChecked(mode == RippleTool);
        rollingTool->setChecked(mode == RollingTool);
        slipTool->setChecked(mode == SlipTool);
        slideTool->setChecked(mode == SlideTool);
    });

    action = new QAction(tr("Scrub While Dragging"), this);
    icon = QIcon::fromTheme("scrub_drag", QIcon(":/icons/oxygen/32x32/actions/scrub_drag.png"));
    action->setIcon(icon);
    action->setCheckable(true);
    action->setChecked(Settings.timelineDragScrub());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineDragScrub(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineDragScrubChanged, action, [=]() {
        action->setChecked(Settings.timelineDragScrub());
    });
    Actions.add("timelineScrubDragAction", action);

    // Patti'studio: ripple mode is presented as the Free / Magnetic timeline switch (DES-009.c).
    action = new QAction(tr("Magnetic Timeline"), this);
    action->setToolTip(tr("Magnetic Timeline (on): moving, trimming and deleting clips shifts the "
                          "following clips and closes gaps.\nFree Timeline (off): clips stay where "
                          "you put them."));
    // Patti'studio: Ctrl+R is Speed/Duration (Premiere).
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
    icon = QIcon::fromTheme("target", QIcon(":/icons/oxygen/32x32/actions/target.png"));
    action->setIcon(icon);
    action->setCheckable(true);
    action->setChecked(Settings.timelineRipple());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineRipple(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineRippleChanged, action, [=]() {
        action->setChecked(Settings.timelineRipple());
    });
    Actions.add("timelineRippleAction", action);

    action = new QAction(tr("Ripple All Tracks"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_R));
    action->setWhatsThis("https://forum.shotcut.org/t/timeline-ripple-all-tracks/23701/1");
    icon = QIcon::fromTheme("ripple-all", QIcon(":/icons/oxygen/32x32/actions/ripple-all.png"));
    action->setIcon(icon);
    action->setCheckable(true);
    action->setChecked(Settings.timelineRippleAllTracks());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineRippleAllTracks(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineRippleAllTracksChanged, action, [=]() {
        action->setChecked(Settings.timelineRippleAllTracks());
    });
    Actions.add("timelineRippleAllTracksAction", action);

    action = new QAction(tr("Ripple Markers"), this);
    action->setShortcut(QKeySequence(Qt::ALT | Qt::Key_R));
    action->setWhatsThis("https://forum.shotcut.org/t/timeline-markers/30535/1");
    icon = QIcon::fromTheme("ripple-marker",
                            QIcon(":/icons/oxygen/32x32/actions/ripple-marker.png"));
    action->setIcon(icon);
    action->setCheckable(true);
    action->setChecked(Settings.timelineRippleMarkers());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineRippleMarkers(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineRippleMarkersChanged, action, [=]() {
        action->setChecked(Settings.timelineRippleMarkers());
    });
    Actions.add("timelineRippleMarkersAction", action);

    action = new QAction(tr("Toggle Ripple And All Tracks"), this);
    // Patti'studio: Ctrl+Shift+R is the Magnetic Timeline switch; no default key.
    connect(action, &QAction::triggered, this, [&]() {
        Settings.setTimelineRippleAllTracks(!Settings.timelineRipple());
        Settings.setTimelineRipple(!Settings.timelineRipple());
    });
    Actions.add("timelineToggleRippleAndAllTracksAction", action);

    action = new QAction(tr("Toggle Ripple, All Tracks, And Markers"), this);
    action->setShortcut(QKeySequence(Qt::ALT | Qt::SHIFT | Qt::Key_R));
    connect(action, &QAction::triggered, this, [&]() {
        Settings.setTimelineRippleAllTracks(!Settings.timelineRipple());
        Settings.setTimelineRipple(!Settings.timelineRipple());
        Settings.setTimelineRippleMarkers(!Settings.timelineRippleMarkers());
    });
    Actions.add("timelineToggleRippleAllTracksAndMarkersAction", action);

    action = new QAction(tr("Show Audio Waveforms"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineShowWaveforms());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineShowWaveforms(checked);
        if (!isVisible() || !m_quickView.rootObject())
            return;
        emit refreshWaveforms();
    });
    connect(&Settings, &ShotcutSettings::timelineShowWaveformsChanged, action, [=]() {
        action->setChecked(Settings.timelineShowWaveforms());
    });
    Actions.add("timelineShowWaveformsAction", action);

    action = new QAction(tr("Use Higher Performance Waveforms"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineFramebufferWaveform());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineFramebufferWaveform(checked);
        if (!isVisible() || !m_quickView.rootObject())
            return;
        if (Settings.timelineFramebufferWaveform()) {
            m_model.reload();
        }
    });
    connect(&Settings, &ShotcutSettings::timelineFramebufferWaveformChanged, action, [=]() {
        action->setChecked(Settings.timelineFramebufferWaveform());
    });
    Actions.add("timelinePerformanceWaveformsAction", action);

    action = new QAction(tr("Show Video Thumbnails"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineShowThumbnails());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineShowThumbnails(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineShowThumbnailsChanged, action, [=]() {
        action->setChecked(Settings.timelineShowThumbnails());
    });
    Actions.add("timelineShowThumbnailsAction", action);

    action = new QAction(tr("Rounded Corners"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineRoundedCorners());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineRoundedCorners(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineRoundedCornersChanged, action, [=]() {
        action->setChecked(Settings.timelineRoundedCorners());
    });
    Actions.add("timelineRoundedCornersAction", action);

    action = new QAction(tr("Sync Zoom With Keyframes"), this);
    action->setCheckable(true);
    action->setChecked(Settings.timelineSyncZoomKeyframes());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineSyncZoomKeyframes(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineSyncZoomKeyframesChanged, action, [=]() {
        action->setChecked(Settings.timelineSyncZoomKeyframes());
    });
    Actions.add("timelineSyncZoomKeyframesAction", action);

    action = new QAction(tr("No"), this);
    action->setCheckable(true);
    action->setChecked(ShotcutSettings::TimelineScrolling::NoScrolling
                       == Settings.timelineScrolling());
    connect(action, &QAction::triggered, this, [&]() {
        Settings.setTimelineScrolling(ShotcutSettings::TimelineScrolling::NoScrolling);
    });
    connect(&Settings, &ShotcutSettings::timelineScrollingChanged, action, [=]() {
        if (ShotcutSettings::TimelineScrolling::NoScrolling == Settings.timelineScrolling())
            action->setChecked(true);
    });
    Actions.add("timelineScrollingNo", action);

    action = new QAction(tr("Page"), this);
    action->setCheckable(true);
    action->setChecked(ShotcutSettings::TimelineScrolling::PageScrolling
                       == Settings.timelineScrolling());
    connect(action, &QAction::triggered, this, [&]() {
        Settings.setTimelineScrolling(ShotcutSettings::TimelineScrolling::PageScrolling);
    });
    connect(&Settings, &ShotcutSettings::timelineScrollingChanged, action, [=]() {
        if (ShotcutSettings::TimelineScrolling::PageScrolling == Settings.timelineScrolling())
            action->setChecked(true);
    });
    Actions.add("timelineScrollingPage", action);

    action = new QAction(tr("Smooth"), this);
    action->setCheckable(true);
    action->setChecked(ShotcutSettings::TimelineScrolling::SmoothScrolling
                       == Settings.timelineScrolling());
    connect(action, &QAction::triggered, this, [&]() {
        Settings.setTimelineScrolling(ShotcutSettings::TimelineScrolling::SmoothScrolling);
    });
    connect(&Settings, &ShotcutSettings::timelineScrollingChanged, action, [=]() {
        if (ShotcutSettings::TimelineScrolling::SmoothScrolling == Settings.timelineScrolling())
            action->setChecked(true);
    });
    Actions.add("timelineScrollingSmooth", action);

    action = new QAction(tr("Center the Playhead"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P));
    action->setCheckable(true);
    action->setChecked(ShotcutSettings::TimelineScrolling::CenterPlayhead
                       == Settings.timelineScrolling());
    connect(action, &QAction::triggered, this, [&]() {
        Settings.setTimelineScrolling(ShotcutSettings::TimelineScrolling::CenterPlayhead);
    });
    connect(&Settings, &ShotcutSettings::timelineScrollingChanged, action, [=]() {
        if (ShotcutSettings::TimelineScrolling::CenterPlayhead == Settings.timelineScrolling())
            action->setChecked(true);
    });
    Actions.add("timelineScrollingCenterPlayhead", action);

    action = new QAction(tr("Scroll to Playhead on Zoom"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_P));
    action->setCheckable(true);
    action->setChecked(Settings.timelineScrollZoom());
    connect(action, &QAction::triggered, this, [&](bool checked) {
        Settings.setTimelineScrollZoom(checked);
    });
    connect(&Settings, &ShotcutSettings::timelineScrollZoomChanged, action, [=]() {
        action->setChecked(Settings.timelineScrollZoom());
    });
    Actions.add("timelineScrollZoomAction", action);

    action = new QAction(tr("Zoom Timeline Out"), this);
    action->setShortcut(QKeySequence(Qt::Key_Minus));
    icon = QIcon::fromTheme("zoom-out", QIcon(":/icons/oxygen/32x32/actions/zoom-out.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isVisible() || !m_quickView.rootObject())
            return;
        emit zoomOut();
    });
    Actions.add("timelineZoomOutAction", action);

    action = new QAction(tr("Zoom Timeline In"), this);
    // Patti'studio: Premiere-style "=" added (unshifted on most keyboards).
    action->setShortcuts({QKeySequence(Qt::Key_Plus), QKeySequence(Qt::Key_Equal)});
    icon = QIcon::fromTheme("zoom-in", QIcon(":/icons/oxygen/32x32/actions/zoom-in.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isVisible() || !m_quickView.rootObject())
            return;
        emit zoomIn();
    });
    Actions.add("timelineZoomInAction", action);

    action = new QAction(tr("Zoom Timeline To Fit"), this);
    // Patti'studio: Premiere default keys.
    action->setShortcuts({QKeySequence(Qt::Key_Backslash), QKeySequence(Qt::Key_0)});
    icon = QIcon::fromTheme("zoom-fit-best",
                            QIcon(":/icons/oxygen/32x32/actions/zoom-fit-best.png"));
    action->setIcon(icon);
    connect(action, &QAction::triggered, this, [&]() {
        if (!isVisible())
            return;
        emit zoomToFit();
    });
    Actions.add("timelineZoomFitAction", action);

    action = new QAction(tr("Generate"), this);
    action->setWhatsThis(
        "https://forum.shotcut.org/t/user-guide-table-of-contents/43285#p-145073-properties-14");
    icon = QIcon::fromTheme("document-new", QIcon(":/icons/oxygen/32x32/actions/document-new.png"));
    action->setIcon(icon);
    {
        QScopedPointer<Mlt::Properties> mltProducers(MLT.repository()->producers());
        QScopedPointer<Mlt::Properties> mltFilters(MLT.repository()->filters());
        auto menu = new QMenu;
        if (mltProducers->get_data("color")) {
            menu->addAction(tr("Color"), this, SLOT(addGenerator()))->setObjectName("color");
            if (mltProducers->get_data("qtext") && mltFilters->get_data("dynamictext")) {
                menu->addAction(tr("Text"), this, SLOT(addGenerator()))->setObjectName("text");
            }
        }
        if (mltProducers->get_data("glaxnimate")) {
            menu->addAction(tr("Drawing/Animation"), this, SLOT(addGenerator()))
                ->setObjectName("glaxnimate");
            menu->addAction(tr("Stickers"), this, []() { MAIN.onElementsDockTriggered(); });
        }
        if (mltProducers->get_data("noise")) {
            menu->addAction(tr("Noise"), this, SLOT(addGenerator()))->setObjectName("noise");
        }
        if (mltProducers->get_data("frei0r.test_pat_B")) {
            menu->addAction(tr("Color Bars"), this, SLOT(addGenerator()))
                ->setObjectName("test_pat_B");
        }
        if (mltProducers->get_data("tone")) {
            menu->addAction(tr("Audio Tone"), this, SLOT(addGenerator()))->setObjectName("tone");
        }
        if (mltProducers->get_data("count")) {
            menu->addAction(tr("Count"), this, SLOT(addGenerator()))->setObjectName("count");
        }
        if (mltProducers->get_data("blipflash")) {
            menu->addAction(tr("Blip Flash"), this, SLOT(addGenerator()))->setObjectName("blipflash");
        }
#if LIBMLT_VERSION_INT >= ((7 << 16) + (41 << 8))
        if (mltProducers->get_data("color")) {
            menu->addAction(tr("Adjustment Clip"), this, SLOT(addGenerator()))
                ->setObjectName("adjustment");
        }
#endif
        action->setMenu(menu);
    }
    Actions.add("timelineNewGenerator", action, windowTitle());

    action = new QAction(tr("Record Audio"), this);
    action->setWhatsThis("https://forum.shotcut.org/t/record-audio-voice-over/33111/1");
    icon = QIcon::fromTheme("audio-input-microphone",
                            QIcon(":/icons/oxygen/32x32/devices/audio-input-microphone.png"));
    action->setIcon(icon);
    action->setCheckable(true);
    action->setChecked(isRecording());
    connect(action, &QAction::triggered, this, [&]() {
        if (isRecording())
            stopRecording();
        else
            recordAudio();
    });
    connect(this, &TimelineDock::isRecordingChanged, action, [=]() {
        action->setChecked(isRecording());
    });
    Actions.add("timelineRecordAudioAction", action);

    action = new QAction(tr("Properties"), this);
    connect(action, &QAction::triggered, this, [&]() { openProperties(); });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        action->setEnabled(!blankIsSelected());
    });
    Actions.add("timelinePropertiesAction", action);

    // Patti'studio (Premiere "Speed/Duration..."): open Properties with the
    // Speed box focused, ready to type 1.5 or 2.
    action = new QAction(tr("Speed/Duration..."), this);
    action->setToolTip(tr("Change the clip speed in Properties"));
    connect(action, &QAction::triggered, this, [&]() {
        if (selection().size() > 1) {
            changeSelectedSpeed();
            return;
        }
        openProperties();
        QTimer::singleShot(0, this, []() {
            for (auto box : MAIN.findChildren<QDoubleSpinBox *>("speedSpinBox")) {
                if (box->isVisible() && box->isEnabled()) {
                    box->setFocus(Qt::OtherFocusReason);
                    box->selectAll();
                    break;
                }
            }
        });
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        action->setEnabled(!blankIsSelected());
    });
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R)); // Patti'studio: Premiere
    Actions.add("timelineSpeedDurationAction", action);

    action = new QAction(tr("Rejoin With Next Clip"), this);
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        if (m_selection.selectedClips.length() == 1 && !selection().isEmpty()) {
            mergeClipWithNext(selection().first().y(), selection().first().x(), false);
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = false;
        if (m_selection.selectedClips.length() == 1 && !selection().isEmpty()) {
            enabled = mergeClipWithNext(selection().first().y(), selection().first().x(), true);
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineMergeWithNextAction", action);

    action = new QAction(tr("Unlink Audio"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_L)); // Patti'studio: Premiere Link/Unlink
    action->setToolTip(tr("Put the clip's audio on its own audio track (Premiere: Unlink)"));
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        if (m_selection.selectedClips.length() == 1 && !selection().isEmpty()) {
            detachAudio(selection().first().y(), selection().first().x());
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = false;
        if (m_selection.selectedClips.length() == 1 && !selection().isEmpty()) {
            int trackIndex = selection().first().y();
            int clipIndex = selection().first().x();
            if (trackIndex >= 0 && clipIndex >= 0) {
                QModelIndex modelIndex = m_model.index(clipIndex, 0, m_model.index(trackIndex));
                if (modelIndex.isValid()) {
                    enabled = !modelIndex.data(MultitrackModel::IsBlankRole).toBool()
                              && !modelIndex.data(MultitrackModel::IsTransitionRole).toBool()
                              && !modelIndex.data(MultitrackModel::IsAudioRole).toBool()
                              && (modelIndex.data(MultitrackModel::AudioIndexRole).toInt() > -1
                                  || modelIndex.data(MultitrackModel::AudioIndexRole).toString()
                                         == "all");
                }
            }
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineDetachAudioAction", action);

    action = new QAction(tr("Freeze Frame"), this);
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_H));
    connect(action, &QAction::triggered, this, [&] { freezeFrame(); });
    Actions.add("timelineFreezeFrameAction", action);
    action->setEnabled(false);
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = true;
        auto clipIndex = -1;
        auto trackIndex = currentTrack();
        if (!selection().isEmpty()) {
            auto &selected = selection().first();
            trackIndex = selected.y();
            clipIndex = selected.x();
            if (trackIndex < 0)
                trackIndex = currentTrack();
            if (clipIndex < 0)
                clipIndex = clipIndexAtPlayhead(trackIndex);

            auto info = m_model.getClipInfo(trackIndex, clipIndex);
            if (info) {
                std::unique_ptr<Mlt::Link> link(MLT.getLink("timeremap", info->producer));
                enabled = !link
                          && QString::fromLatin1(info->producer->get("mlt_service"))
                                 .startsWith("avformat");
            } else {
                enabled = false;
            }
        }
        action->setEnabled(enabled);
    });
    action = new QAction(tr("Align To Reference Track"), this);
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        if (m_selection.selectedClips.length() > 0) {
            alignSelectedClips();
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = false;
        foreach (auto point, selection()) {
            // At least one selected item must be a valid clip
            if (!isBlank(point.y(), point.x()) && !isTransition(point.y(), point.x())) {
                enabled = true;
                break;
            }
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineAlignToReferenceAction", action);

    action = new QAction(tr("Audio Mixing Assistant..."), this);
    connect(action, &QAction::triggered, this, [&]() {
        if (m_model.trackList().size() > 0)
            showAudioMixingAssistantDialog();
        else
            QMessageBox::information(this,
                                     tr("Audio Mixing Assistant"),
                                     tr("Add a track to the timeline to use the Audio Mixing "
                                        "Assistant."));
    });
    Actions.add("timelineAudioMixingAssistantAction", action);

    // Patti'studio: Premiere "Paste Attributes": pastes the effects of a clip copied
    // with Ctrl+C, or effects copied in Effect Controls.
    action = new QAction(tr("Paste Attributes"), this);
    action->setToolTip(tr("Apply the effects of the copied clip to the selected clips"));
    action->setShortcut(QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_V));
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        if (m_selection.selectedClips.length() > 0) {
            applyCopiedFiltersToSelectdClips();
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = false;
        foreach (auto point, selection()) {
            // At least one selected item must be a valid clip
            if (!isBlank(point.y(), point.x()) && !isTransition(point.y(), point.x())) {
                enabled = true;
                break;
            }
        }
        if (enabled) {
            auto s = QGuiApplication::clipboard()->text();
            enabled = s.contains(kShotcutFiltersClipboard) || MLT.isMltXml(s);
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineApplyCopiedFiltersAction", action);

    action = new QAction(tr("Update Thumbnails"), this);
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        foreach (auto point, selection()) {
            if (!isBlank(point.y(), point.x()) && !isTransition(point.y(), point.x())) {
                emit updateThumbnails(point.y(), point.x());
            }
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = false;
        if (Settings.timelineShowThumbnails()) {
            foreach (auto point, selection()) {
                // At least one selected item must be a valid clip
                if (!isBlank(point.y(), point.x()) && !isTransition(point.y(), point.x())) {
                    enabled = true;
                    break;
                }
            }
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineUpdateThumbnailsAction", action);

    action = new QAction(tr("Rebuild Audio Waveform"), this);
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        foreach (auto point, selection()) {
            if (!isBlank(point.y(), point.x()) && !isTransition(point.y(), point.x())) {
                remakeAudioLevels(point.y(), point.x());
            }
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        bool enabled = false;
        if (Settings.timelineShowWaveforms()) {
            foreach (auto point, selection()) {
                // At least one selected item must be a valid clip
                if (!isBlank(point.y(), point.x()) && !isTransition(point.y(), point.x())) {
                    enabled = true;
                    break;
                }
            }
        }
        action->setEnabled(enabled);
    });
    Actions.add("timelineRebuildAudioWaveformAction", action);

    action = new QAction(tr("Ripple Trim Clip In"), this);
    // Patti'studio: Premiere-style Q added.
    action->setShortcut(QKeySequence(Qt::Key_Q)); // Shift+I is Go to In (Premiere)
    connect(action, &QAction::triggered, this, [&]() {
        trimClipAtPlayhead(TimelineDock::TrimInPoint, true);
    });
    Actions.add("timelineRippleTrimClipInAction", action);

    action = new QAction(tr("Ripple Trim Clip Out"), this);
    // Patti'studio: Premiere-style W added.
    action->setShortcut(QKeySequence(Qt::Key_W)); // Shift+O is Go to Out (Premiere)
    connect(action, &QAction::triggered, this, [&]() {
        trimClipAtPlayhead(TimelineDock::TrimOutPoint, true);
    });
    Actions.add("timelineRippleTrimClipOutAction", action);

    action = new QAction(tr("Group/Ungroup"), this);
    action->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_G), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_G)});
    action->setEnabled(false);
    connect(action, &QAction::triggered, this, [&]() {
        auto selectedClips = selection();
        if (selectedClips.size() <= 1) {
            LOG_ERROR() << "Not enough clips selected" << selectedClips.size();
            return;
        }
        auto firstClip = m_model.getClipInfo(selectedClips[0].y(), selectedClips[0].x());
        if (firstClip->cut->property_exists(kShotcutGroupProperty)) {
            // First clip is in a group. Need to ungroup
            Timeline::UngroupCommand *ungroupCommand = new Timeline::UngroupCommand(m_model);
            foreach (auto point, selectedClips) {
                ungroupCommand->removeFromGroup(point.y(), point.x());
            }
            MAIN.undoStack()->push(ungroupCommand);
        } else {
            // First clip is not in a group - group
            Timeline::GroupCommand *groupCommand = new Timeline::GroupCommand(m_model);
            foreach (auto point, selectedClips) {
                groupCommand->addToGroup(point.y(), point.x());
            }
            MAIN.undoStack()->push(groupCommand);
        }
    });
    connect(this, &TimelineDock::selectionChanged, action, [=]() {
        action->setEnabled(selection().size() > 1);
    });
    Actions.add("timelineGroupAction", action);
}

int TimelineDock::addTrackIfNeeded(TrackType trackType)
{
    // See if current track matches with no clips at playhead and beyond
    bool addTrack = true;
    auto trackIndex = currentTrack();
    // Hunt for next available track
    while (addTrack && trackIndex >= 0 && trackIndex < m_model.trackList().size()) {
        auto clipIndex = clipIndexAtPosition(trackIndex, position());
        if (clipIndex == -1
            || (isBlank(trackIndex, clipIndex) && clipIndex >= clipCount(trackIndex) - 1)) {
            // This track is available if correct type
            addTrack = m_model.trackList().at(trackIndex).type != trackType;
        }
        if (addTrack)
            // Still looking
            trackIndex += (trackType == AudioTrackType) ? 1 : -1;
    }
    // Add track if needed
    if (addTrack) {
        trackIndex = (trackType == AudioTrackType) ? addAudioTrack() : addVideoTrack();
        setCurrentTrack(trackIndex);
    }
    return trackIndex;
}

void TimelineDock::getSelectionRange(int *start, int *end)
{
    auto selected = selection();
    if (selected.isEmpty()) {
        *start = -1;
        *end = -1;
        return;
    }

    // Find the earliest start and the latest end in the selection
    *start = std::numeric_limits<int>::max();
    *end = std::numeric_limits<int>::min();
    for (const auto &clip : selected) {
        auto info = m_model.getClipInfo(clip.y(), clip.x());
        if (info) {
            if (info->start < *start) {
                *start = info->start;
            }
            if ((info->start + info->frame_count) > *end) {
                *end = info->start + info->frame_count;
            }
        }
    }
}

void TimelineDock::setPosition(int position)
{
    if (!m_model.tractor())
        return;
    if (position <= m_model.tractor()->get_length()) {
        emit seeked(position);
    } else {
        m_position = m_model.tractor()->get_length();
        emit positionChanged(m_position);
    }
}

Mlt::Producer TimelineDock::producerForClip(int trackIndex, int clipIndex)
{
    Mlt::Producer result;
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (info) {
        result = Mlt::Producer(info->producer);
    }
    return result;
}

int TimelineDock::clipIndexAtPlayhead(int trackIndex)
{
    return clipIndexAtPosition(trackIndex, m_position);
}

int TimelineDock::clipIndexAtPosition(int trackIndex, int position)
{
    int result = -1;
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (trackIndex >= 0 && trackIndex < m_model.trackList().size()) {
        int i = m_model.trackList().at(trackIndex).mlt_index;
        QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
        if (track) {
            Mlt::Playlist playlist(*track);
            result = playlist.get_clip_index_at(position);
            if (result >= playlist.count())
                result = -1;
        }
    }
    return result;
}

bool TimelineDock::isBlank(int trackIndex, int clipIndex)
{
    return trackIndex >= 0 && clipIndex >= 0
           && m_model.index(clipIndex, 0, m_model.index(trackIndex))
                  .data(MultitrackModel::IsBlankRole)
                  .toBool();
}

bool TimelineDock::clipsAreSelected()
{
    const QList<QPoint> &selection = m_selection.selectedClips;
    return selection.size() > 0 && !isBlank(selection[0].y(), selection[0].x());
}

bool TimelineDock::blankIsSelected()
{
    const QList<QPoint> &selection = m_selection.selectedClips;
    return selection.size() == 1 && isBlank(selection[0].y(), selection[0].x());
}

bool TimelineDock::nothingIsSelected()
{
    const QList<QPoint> &selection = m_selection.selectedClips;
    return selection.size() == 0 && !m_selection.isMultitrackSelected
           && m_selection.selectedTrack == -1;
}

bool TimelineDock::isTransition(int trackIndex, int clipIndex)
{
    return trackIndex >= 0 && clipIndex >= 0
           && m_model.index(clipIndex, 0, m_model.index(trackIndex))
                  .data(MultitrackModel::IsTransitionRole)
                  .toBool();
}

bool TimelineDock::isEmptyTrack(Mlt::Playlist &playlist)
{
    return playlist.count() == 1 && playlist.is_blank(0);
}

void TimelineDock::onWarnTrackLocked()
{
    emit showStatusMessage(tr("This track is locked"));
}

void TimelineDock::emitNonSeekableWarning()
{
    emit showStatusMessage(tr("You cannot add a non-seekable source."));
}

void TimelineDock::emitClipExtendStatus(int cappedOut, int requestedOut, int currentOut)
{
    if (cappedOut < requestedOut) {
        if (cappedOut <= currentOut) {
            emit showStatusMessage(tr("Not enough space to extend the clip"));
        } else {
            emit showStatusMessage(tr("Not enough space; clip extended as far as possible"));
        }
    }
}

void TimelineDock::addTrackIfNeeded(int trackIndex, Mlt::Producer *srcTrack)
{
    const auto n = m_model.trackList().size();
    if (trackIndex >= n) {
        if (m_selection.selectedTrack != -1)
            setSelection();
        if (srcTrack->get_int(kAudioTrackProperty)
            || (n > 0 && m_model.trackList()[n - 1].type == AudioTrackType)) {
            MAIN.undoStack()->push(
                new Timeline::InsertTrackCommand(m_model, trackIndex, AudioTrackType));
        } else {
            MAIN.undoStack()->push(
                new Timeline::InsertTrackCommand(m_model, trackIndex, VideoTrackType));
        }
    }
}

void TimelineDock::chooseClipAtPosition(int position, int &trackIndex, int &clipIndex)
{
    QScopedPointer<Mlt::Producer> clip;

    // Start by checking for a hit at the specified track
    if (trackIndex != -1 && !isTrackLocked(trackIndex)) {
        clipIndex = clipIndexAtPosition(trackIndex, position);
        if (clipIndex != -1 && !isBlank(trackIndex, clipIndex))
            return;
    }

    // Next we try the current track
    trackIndex = currentTrack();
    clipIndex = qMin(clipIndexAtPosition(trackIndex, position), clipCount(trackIndex) - 1);

    if (!isTrackLocked(trackIndex) && clipIndex != -1 && !isBlank(trackIndex, clipIndex)) {
        return;
    }

    // if there was no hit, look through the other tracks
    for (trackIndex = 0; trackIndex < m_model.trackList().size(); (trackIndex)++) {
        if (trackIndex == currentTrack())
            continue;
        if (isTrackLocked(trackIndex))
            continue;
        clipIndex = clipIndexAtPosition(trackIndex, position);
        if (clipIndex != -1 && !isBlank(trackIndex, clipIndex))
            return;
    }

    // As last resort choose blank on current track
    trackIndex = currentTrack();
    if (!isTrackLocked(trackIndex)) {
        clipIndex = clipIndexAtPosition(trackIndex, position);
        if (clipIndex != -1)
            return;
    }

    trackIndex = -1;
    clipIndex = -1;
}

int TimelineDock::clipCount(int trackIndex) const
{
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (trackIndex >= 0 && trackIndex < m_model.trackList().size()) {
        int i = m_model.trackList().at(trackIndex).mlt_index;
        QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
        if (track) {
            Mlt::Playlist playlist(*track);
            if (playlist.is_valid())
                return playlist.count();
        }
    }
    return 0;
}

void TimelineDock::setCurrentTrack(int currentTrack)
{
    if (currentTrack != m_currentTrack) {
        m_currentTrack = currentTrack;
        emit currentTrackChanged();
    }
}

/*!
    \qmlproperty int TimelineDock::currentTrack
    \brief The zero-based index of the currently focused timeline track. Settable.
*/

int TimelineDock::currentTrack() const
{
    return qBound(0,
                  m_currentTrack,
                  m_model.trackList().isEmpty() ? 0 : m_model.trackList().size() - 1);
}

void TimelineDock::setSelectionFromJS(const QVariantList &list)
{
    QList<QPoint> points;
    for (const auto &v : list) {
        points << v.toPoint();
    }
    setSelection(points);
}

void TimelineDock::setSelection(QList<QPoint> newSelection, int trackIndex, bool isMultitrack)
{
    if (newSelection != selection() || trackIndex != m_selection.selectedTrack
        || isMultitrack != m_selection.isMultitrackSelected) {
        LOG_DEBUG() << "Changing selection to" << newSelection << " trackIndex" << trackIndex
                    << "isMultitrack" << isMultitrack;
        m_selection.selectedClips = newSelection;
        m_selection.selectedTrack = trackIndex;
        m_selection.isMultitrackSelected = isMultitrack;
        // Save the selection in case it will be restored later due to a player tab change.
        m_savedSelectionUuids = selectionUuids();
        m_selectionSignalTimer.start();
    }
}

/*!
    \qmlproperty list<var> TimelineDock::selection
    \brief The current clip selection as a list of \c {point} values where \c x is the
    track index and \c y is the clip index. Settable.
*/

QVariantList TimelineDock::selectionForJS() const
{
    QVariantList result;
    foreach (auto point, selection())
        result << QVariant(point);
    return result;
}

const QList<QPoint> TimelineDock::selection() const
{
    if (!m_quickView.rootObject())
        return QList<QPoint>();
    return m_selection.selectedClips;
}

const QVector<QUuid> TimelineDock::selectionUuids()
{
    QVector<QUuid> result;
    for (const auto &clip : selection()) {
        auto info = m_model.getClipInfo(clip.y(), clip.x());
        if (info && info->cut && info->cut->is_blank()) {
            result << MLT.ensureHasUuid(*info->cut);
        } else if (info && info->producer && info->producer->is_valid()) {
            result << MLT.ensureHasUuid(*info->producer);
        }
    }
    return result;
}

const QList<QPoint> TimelineDock::uuidsToSelection(QVector<QUuid> uuids) const
{
    QList<QPoint> points;
    for (int trackIndex = 0; trackIndex < m_model.trackList().size() && uuids.size() > 0;
         trackIndex++) {
        int i = m_model.trackList().at(trackIndex).mlt_index;
        QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
        if (track) {
            Mlt::Playlist playlist(*track);
            for (int clipIndex = 0; clipIndex < playlist.count() && uuids.size() > 0; clipIndex++) {
                Mlt::ClipInfo *info;
                if ((info = playlist.clip_info(clipIndex))) {
                    for (int i = 0; i < uuids.size(); i++) {
                        if (MLT.uuid(*info->producer) == uuids[i]
                            || MLT.uuid(*info->cut) == uuids[i]) {
                            points << QPoint(clipIndex, trackIndex);
                            uuids.removeAt(i);
                            break;
                        }
                    }
                    delete info;
                }
            }
        }
    }
    return points;
}

void TimelineDock::saveAndClearSelection()
{
    m_savedSelectedTrack = m_selection.selectedTrack;
    m_savedIsMultitrackSelected = m_selection.isMultitrackSelected;
    m_savedSelectionUuids = selectionUuids();
    m_selection.selectedClips = QList<QPoint>();
    m_selection.selectedTrack = -1;
    m_selection.isMultitrackSelected = false;
    emit selectionChanged();
}

/*!
    \qmlmethod void TimelineDock::restoreSelection()
    \brief Restores the previously saved clip selection.
*/

void TimelineDock::restoreSelection()
{
    QList<QPoint> restoredSelection = uuidsToSelection(m_savedSelectionUuids);
    setSelection(restoredSelection, m_savedSelectedTrack, m_savedIsMultitrackSelected);
}

/*!
    \qmlmethod list<var> TimelineDock::getGroupForClip(int trackIndex, int clipIndex)
    \brief Returns the list of all clip coordinates (\c {point} values) in the same group
    as the clip at (\a trackIndex, \a clipIndex).
*/

QVariantList TimelineDock::getGroupForClip(int trackIndex, int clipIndex)
{
    QVariantList result;

    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info || !info->cut) {
        return result;
    }
    if (!info->cut->property_exists(kShotcutGroupProperty)) {
        result << QPoint(clipIndex, trackIndex);
    } else {
        int group = info->cut->get_int(kShotcutGroupProperty);
        for (int trackIndex = 0; trackIndex < m_model.trackList().size(); trackIndex++) {
            int i = m_model.trackList().at(trackIndex).mlt_index;
            QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
            if (track) {
                Mlt::Playlist playlist(*track);
                for (int clipIndex = 0; clipIndex < playlist.count(); clipIndex++) {
                    QScopedPointer<Mlt::ClipInfo> info(playlist.clip_info(clipIndex));
                    if (info && info->cut && info->cut->property_exists(kShotcutGroupProperty)
                        && info->cut->get_int(kShotcutGroupProperty) == group) {
                        result << QPoint(clipIndex, trackIndex);
                    }
                }
            }
        }
    }
    return result;
}

void TimelineDock::selectClipUnderPlayhead()
{
    int track = -1, clip = -1;
    chooseClipAtPosition(m_position, track, clip);
    if (clip == -1) {
        if (isTrackLocked(currentTrack())) {
            emit warnTrackLocked(currentTrack());
            return;
        }
        int idx = clipIndexAtPlayhead(-1);
        if (idx == -1)
            setSelection();
        else
            setSelection(QList<QPoint>() << QPoint(idx, track));
        return;
    }

    if (track != -1) {
        setCurrentTrack(track);
        setSelection(QList<QPoint>() << QPoint(clip, track));
    }
}

int TimelineDock::centerOfClip(int trackIndex, int clipIndex)
{
    auto clip = m_model.getClipInfo(trackIndex, clipIndex);
    return clip ? clip->start + clip->frame_count / 2 : -1;
}

bool TimelineDock::isTrackLocked(int trackIndex) const
{
    if (trackIndex < 0 || trackIndex >= m_model.trackList().size())
        return false;
    int i = m_model.trackList().at(trackIndex).mlt_index;
    QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
    return track->get_int(kTrackLockProperty);
}

void TimelineDock::trimClipAtPlayhead(TrimLocation location, bool ripple)
{
    int trackIndex = currentTrack(), clipIndex = -1;
    chooseClipAtPosition(m_position, trackIndex, clipIndex);
    if (trackIndex < 0 || clipIndex < 0)
        return;
    setCurrentTrack(trackIndex);

    int i = m_model.trackList().at(trackIndex).mlt_index;
    QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
    if (!track)
        return;

    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info)
        return;

    if (location == TrimInPoint) {
        MAIN.undoStack()->push(new Timeline::TrimClipInCommand(m_model,
                                                               m_markersModel,
                                                               trackIndex,
                                                               clipIndex,
                                                               m_position - info->start,
                                                               ripple));
        if (ripple)
            setPosition(info->start);
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex,
                                         clipIndex,
                                         m_updateCommand->position() + m_position - info->start);
        emit MAIN.serviceInChanged(m_position - info->start, info->producer);
    } else {
        int delta = info->start + info->frame_count - m_position;
        if (!m_model.trimClipOutValid(trackIndex, clipIndex, delta, ripple))
            return;
        MAIN.undoStack()->push(new Timeline::TrimClipOutCommand(m_model,
                                                                m_markersModel,
                                                                trackIndex,
                                                                clipIndex,
                                                                delta,
                                                                ripple));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex, -1);
    }
}

/*!
    \qmlmethod void TimelineDock::openProperties()
    \brief Opens the Properties panel for the currently selected clip. Static method.
*/

void TimelineDock::openProperties()
{
    MAIN.onPropertiesDockTriggered(true);
}

void TimelineDock::emitSelectedChanged(const QVector<int> &roles)
{
    if (selection().isEmpty())
        return;
    auto point = selection().first();
    auto index = model()->makeIndex(point.y(), point.x());
    emit model()->dataChanged(index, index, roles);
}

void TimelineDock::clearSelectionIfInvalid()
{
    if (m_model.isBulkUpdating()) {
        // Defer until the bulk update (e.g. a multi-step History dock jump)
        // finishes, rather than redoing this on every intermediate step.
        m_pendingClearSelectionIfInvalid = true;
        return;
    }
    m_pendingClearSelectionIfInvalid = false;
    QList<QPoint> newSelection;
    foreach (auto clip, selection()) {
        if (clip.x() >= clipCount(clip.y()))
            continue;

        newSelection << QPoint(clip.x(), clip.y());
    }
    setSelection(newSelection, m_selection.selectedTrack, m_selection.isMultitrackSelected);
}

void TimelineDock::onBulkUpdateFinished()
{
    if (m_pendingClearSelectionIfInvalid)
        clearSelectionIfInvalid();
}

/*!
    \qmlmethod void TimelineDock::insertTrack()
    \brief Inserts a new track of the same type as the current track above it.
*/

void TimelineDock::insertTrack()
{
    if (m_selection.selectedTrack != -1)
        setSelection();
    MAIN.undoStack()->push(new Timeline::InsertTrackCommand(m_model, currentTrack()));
}

/*!
    \qmlmethod void TimelineDock::insertAudioTrack()
    \brief Inserts a new audio track above the current track.
*/

void TimelineDock::insertAudioTrack()
{
    if (m_selection.selectedTrack != -1)
        setSelection();
    MAIN.undoStack()->push(
        new Timeline::InsertTrackCommand(m_model, currentTrack(), AudioTrackType));
}

/*!
    \qmlmethod void TimelineDock::insertVideoTrack()
    \brief Inserts a new video track above the current track.
*/

void TimelineDock::insertVideoTrack()
{
    if (m_selection.selectedTrack != -1)
        setSelection();
    MAIN.undoStack()->push(
        new Timeline::InsertTrackCommand(m_model, currentTrack(), VideoTrackType));
}

/*!
    \qmlmethod void TimelineDock::removeTrack()
    \brief Removes the current track (and all its clips) from the timeline.
*/

void TimelineDock::removeTrack()
{
    if (m_model.trackList().size() > 0) {
        int trackIndex = currentTrack();
        MAIN.undoStack()->push(new Timeline::RemoveTrackCommand(m_model, trackIndex));
        if (trackIndex >= m_model.trackList().count())
            setCurrentTrack(m_model.trackList().count() - 1);
    }
}

/*!
    \qmlmethod void TimelineDock::moveTrack(int fromTrackIndex, int toTrackIndex)
    \brief Moves the track at \a fromTrackIndex to \a toTrackIndex.
*/

void TimelineDock::moveTrack(int fromTrackIndex, int toTrackIndex)
{
    const TrackList &trackList = m_model.trackList();
    if (fromTrackIndex >= trackList.size()) {
        LOG_DEBUG() << "From track index out of bounds" << fromTrackIndex;
        return;
    }
    if (toTrackIndex >= trackList.size()) {
        LOG_DEBUG() << "To track index out of bounds" << toTrackIndex;
        return;
    }
    if (trackList[fromTrackIndex].type != trackList[toTrackIndex].type) {
        LOG_DEBUG() << "From/To track types do not match";
        return;
    }
    MAIN.undoStack()->push(new Timeline::MoveTrackCommand(m_model, fromTrackIndex, toTrackIndex));
    setCurrentTrack(toTrackIndex);
}

/*!
    \qmlmethod void TimelineDock::moveTrackUp()
    \brief Moves the current track one position upward.
*/

void TimelineDock::moveTrackUp()
{
    int trackIndex = currentTrack();
    const TrackList &trackList = m_model.trackList();
    if (trackIndex >= trackList.size()) {
        LOG_DEBUG() << "Track Index out of bounds" << trackIndex;
        return;
    }
    if (trackList[trackIndex].type == VideoTrackType) {
        bool topVideo = true;
        foreach (const Track &t, trackList) {
            if (t.type == VideoTrackType && t.number > trackList[trackIndex].number) {
                topVideo = false;
                break;
            }
        }
        if (topVideo) {
            MAIN.showStatusMessage(
                tr("Track %1 was not moved").arg(m_model.getTrackName(trackIndex)));
            return;
        }
    }
    if (trackList[trackIndex].number == 0 && trackList[trackIndex].type == AudioTrackType) {
        MAIN.showStatusMessage(tr("Can not move audio track above video track"));
        return;
    }
    MAIN.undoStack()->push(new Timeline::MoveTrackCommand(m_model, trackIndex, trackIndex - 1));
    setCurrentTrack(trackIndex - 1);
}

/*!
    \qmlmethod void TimelineDock::moveTrackDown()
    \brief Moves the current track one position downward.
*/

void TimelineDock::moveTrackDown()
{
    int trackIndex = currentTrack();
    const TrackList &trackList = m_model.trackList();
    if (trackIndex >= trackList.size()) {
        LOG_DEBUG() << "Track Index out of bounds" << trackIndex;
        return;
    }
    if (trackList[trackIndex].number == 0 && trackList[trackIndex].type == VideoTrackType) {
        MAIN.showStatusMessage(tr("Can not move video track below audio track"));
        return;
    }
    if (trackList[trackIndex].type == AudioTrackType) {
        bool bottomAudio = true;
        foreach (const Track &t, trackList) {
            if (t.type == AudioTrackType && t.number > trackList[trackIndex].number) {
                bottomAudio = false;
                break;
            }
        }
        if (bottomAudio) {
            MAIN.showStatusMessage(
                tr("Track %1 was not moved").arg(m_model.getTrackName(trackIndex)));
            return;
        }
    }
    MAIN.undoStack()->push(new Timeline::MoveTrackCommand(m_model, trackIndex, trackIndex + 1));
    setCurrentTrack(trackIndex + 1);
}

/*!
    \qmlmethod bool TimelineDock::mergeClipWithNext(int trackIndex, int clipIndex, bool dryrun)
    \brief Merges the clip at \a clipIndex with the following clip on \a trackIndex.
    If \a dryrun is \c true the merge is validated but not applied; returns \c true when valid.
*/

bool TimelineDock::mergeClipWithNext(int trackIndex, int clipIndex, bool dryrun)
{
    if (dryrun)
        return m_model.mergeClipWithNext(trackIndex, clipIndex, true);

    MAIN.undoStack()->push(new Timeline::MergeCommand(m_model, trackIndex, clipIndex));

    return true;
}

int TimelineDock::limitClipOut(
    Mlt::Playlist &playlist, int clipIndex, int in, int frameCount, int out)
{
    if (!Settings.timelineRipple() && (clipIndex + 1) < playlist.count()) {
        if (playlist.is_blank(clipIndex + 1))
            out = qMin(out, in + frameCount - 1 + playlist.clip_length(clipIndex + 1));
        else
            out = qMin(out, in + frameCount - 1);
    }
    return out;
}

// Patti'studio: save an editable sequence and reference it as a virtual clip.
void TimelineDock::nestSelectedClips()
{
    auto clips = selection();
    if (clips.size() < 2) {
        emit showStatusMessage(tr("Select adjacent clips on one track."));
        return;
    }
    std::sort(clips.begin(), clips.end(), [](QPoint a, QPoint b) { return a.x() < b.x(); });
    const int track = clips.first().y();
    if (isTrackLocked(track))
        return;
    Mlt::Playlist sequence(MLT.profile());
    int start = -1, length = 0;
    for (int i = 0; i < clips.size(); ++i) {
        const int index = clips[i].x();
        if (clips[i].y() != track || index != clips.first().x() + i || isBlank(track, index)
            || isTransition(track, index) || (index && isTransition(track, index - 1))
            || (index + 1 < clipCount(track) && isTransition(track, index + 1))) {
            emit showStatusMessage(tr("Nest requires adjacent clips on one track without transitions."));
            return;
        }
        auto info = m_model.getClipInfo(track, index);
        if (!info || !info->producer)
            return;
        if (!i)
            start = info->start;
        // Clone so building the child does not rewire the live project.
        const auto xml = MLT.XML(info->producer).toUtf8();
        Mlt::Producer copy(MLT.profile(), "xml-string", xml.constData());
        if (!copy.is_valid() || sequence.append(copy, info->frame_in, info->frame_out))
            return;
        length += info->frame_count;
    }
    Mlt::Tractor child(MLT.profile());
    child.set_track(sequence, 0);
    const auto xml = MLT.XML(&child, true).toUtf8();
    if (xml.isEmpty())
        return;
    auto path = QFileDialog::getSaveFileName(this, tr("Save nested sequence as a new project"),
                                             QString(), tr("MLT project (*.mlt)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(".mlt", Qt::CaseInsensitive))
        path += ".mlt";
    QFile output(path);
    if (!output.open(QIODevice::WriteOnly | QIODevice::NewOnly) || output.write(xml) != xml.size()
        || !output.flush()) {
        emit showStatusMessage(tr("Choose a new writable file. Timeline unchanged."));
        return;
    }
    output.close();
    auto nested = Util::openMltVirtualClip(path);
    if (!nested.is_valid() || nested.get_playtime() != length || isTrackLocked(track)) {
        emit showStatusMessage(tr("Could not verify nested duration. Timeline unchanged."));
        return;
    }
    const auto saved = MLT.XML(&nested);
    Mlt::Producer check(MLT.profile(), "xml-string", saved.toUtf8().constData());
    if (!check.is_valid() || check.get_playtime() != length)
        return;
    setSelection();
    auto command = new Timeline::OverwriteCommand(m_model, track, start, saved, false);
    command->setText(tr("Nest selected clips"));
    MAIN.undoStack()->push(command);
    emit showStatusMessage(tr("Keep the nested project with your media. Undo restores the original clips."));
}

// Patti'studio: prepare the entire retime before touching the timeline.
void TimelineDock::changeSelectedSpeed()
{
    auto clips = selection();
    bool ok = false;
    const double speed = QInputDialog::getDouble(
        this, tr("Speed/Duration"),
        tr("Set speed (1 = normal). Tracks ripple independently and may lose sync.\n"
           "Locked tracks, stills and clips touching transitions are skipped."),
        1., 0.05, 32., 3, &ok);
    if (!ok || clips != selection())
        return;
    std::sort(clips.begin(), clips.end(), [](QPoint a, QPoint b) {
        return a.y() == b.y() ? a.x() > b.x() : a.y() > b.y();
    });
    struct Edit { QPoint clip; int start; QString xml; };
    QList<Edit> edits;
    for (const auto &clip : clips) {
        const int t = clip.y(), i = clip.x();
        if (isTrackLocked(t) || isBlank(t, i) || isTransition(t, i)
            || (i > 0 && isTransition(t, i - 1))
            || (i + 1 < clipCount(t) && isTransition(t, i + 1)))
            continue;
        auto info = m_model.getClipInfo(t, i);
        if (!info || !info->producer)
            continue;
        auto src = info->producer;
        const QString service = QString::fromUtf8(src->get("mlt_service"));
        if (src->get_int(kShotcutVirtualClip) || (service == "timewarp" && src->get_double("warp_speed") <= 0)
            || (!service.startsWith("avformat") && service != "timewarp"
                && !(service == "chain" && QString::fromUtf8(src->get(kShotcutProducerProperty)) == "avformat")))
            continue;
        const double prior = Util::GetSpeedFromProducer(src);
        if (prior <= 0 || qFuzzyCompare(prior, speed))
            continue;
        const auto path = Util::GetFilenameFromProducer(src, false).toUtf8();
        Mlt::Properties number;
        number.set("speed", speed);
        std::unique_ptr<Mlt::Producer> dst;
        if (speed == 1.)
            dst.reset(new Mlt::Chain(MLT.profile(), path.constData()));
        else {
            const auto uri = QByteArray("timewarp:") + number.get("speed") + ":" + path;
            dst.reset(new Mlt::Producer(MLT.profile(), uri.constData()));
            dst->set(kShotcutProducerProperty, "avformat");
        }
        if (path.isEmpty() || !dst->is_valid()) {
            emit showStatusMessage(tr("Cannot reopen selection. Speed unchanged."));
            return;
        }
        Util::passProducerProperties(src, dst.get());
        Util::updateCaption(dst.get());
        Mlt::Controller::copyFilters(*src, *dst, false, MLT.FILTER_INDEX_ALL);
        const double ratio = prior / speed;
        const int length = qMax(1, qRound(info->length * ratio));
        const int in = qMin(length - 1, qRound(info->frame_in * ratio));
        const int out = qBound(in, qRound((info->frame_out + 1) * ratio) - 1, length - 1);
        dst->set("length", length);
        dst->set_in_and_out(in, out);
        MLT.adjustClipFilters(*dst, info->frame_in, info->frame_out,
                              in - info->frame_in, info->frame_out - out, 0);
        const auto xml = MLT.XML(dst.get());
        if (xml.isEmpty())
            return;
        edits.append(Edit{clip, info->start, xml});
    }
    if (!edits.isEmpty()) {
        setSelection();
        MAIN.undoStack()->beginMacro(tr("Change selected clip speeds"));
        for (const auto &e : edits) {
            auto cmd = new Timeline::UpdateCommand(*this, e.clip.y(), e.clip.x(), e.start);
            cmd->setXmlAfter(e.xml);
            cmd->setRipple(true);
            cmd->setRippleAllTracks(false);
            MAIN.undoStack()->push(cmd);
        }
        MAIN.undoStack()->endMacro();
    }
    emit showStatusMessage(tr("Speed changed on %1 of %2 clips.").arg(edits.size()).arg(clips.size()));
}

void TimelineDock::onProducerChanged(Mlt::Producer *after)
{
    int trackIndex = currentTrack();
    if (trackIndex < 0 || selection().isEmpty() || !m_updateCommand || !after || !after->is_valid())
        return;
    trackIndex = selection().first().y();
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    int previewPosition = -1;
    auto resetRippleAll = true;
    int i = m_model.trackList().at(trackIndex).mlt_index;
    QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
    if (track) {
        // Ensure the new XML has same in/out point as selected clip by making
        // a copy of the changed producer and copying the in/out from timeline.
        Mlt::Playlist playlist(*track);
        int clipIndex = selection().first().x();
        QScopedPointer<Mlt::ClipInfo> info(playlist.clip_info(clipIndex));
        if (info) {
            QString oldServiceName = info->producer->get("mlt_service");
            QString newServiceName = after->get("mlt_service");
            if (oldServiceName == "timewarp" || newServiceName == "timewarp") {
                double oldSpeed = oldServiceName != "timewarp"
                                      ? 1.0
                                      : info->producer->get_double("warp_speed");
                double newSpeed = newServiceName != "timewarp" ? 1.0
                                                               : after->get_double("warp_speed");
                double speedRatio = oldSpeed / newSpeed;
                int length = qMax(1, qRound(info->length * speedRatio));
                int in = qMin(qRound(info->frame_in * speedRatio), length - 1);
                int out = qBound(in, qRound((info->frame_out + 1) * speedRatio) - 1, length - 1);
                int uncappedOut = out;
                out = limitClipOut(playlist, clipIndex, in, info->frame_count, out);
                emitClipExtendStatus(out, uncappedOut, info->frame_out);
                if (m_position >= info->start && m_position < info->start + info->frame_count)
                    previewPosition = info->start
                        + qBound(0, qRound((m_position - info->start) * speedRatio), out - in);
                after->set_in_and_out(in, out);
                // Adjust filters.
                MLT.adjustClipFilters(*after,
                                      info->frame_in,
                                      info->frame_out,
                                      in - info->frame_in,
                                      info->frame_out - out,
                                      0);
                resetRippleAll = false;
            } else if (newServiceName == "qimage" || newServiceName == "pixbuf") {
                int oldLength = info->frame_out - info->frame_in;
                int newLength = after->get_out() - after->get_in();
                int lengthDelta = newLength - oldLength;
                if (lengthDelta != 0) {
                    int in = after->get_in();
                    int requestedOut = after->get_out();
                    int out = limitClipOut(playlist, clipIndex, in, info->frame_count, requestedOut);
                    emitClipExtendStatus(out, requestedOut, info->frame_out);
                    after->set_in_and_out(in, out);
                    // Adjust filters.
                    MLT.adjustClipFilters(*after,
                                          info->frame_in,
                                          info->frame_out,
                                          0,
                                          -lengthDelta,
                                          0);
                }
            } else if (after->property_exists(kNewFrameOutProperty)) {
                int requestedNewOut = qMin(after->get_int(kNewFrameOutProperty),
                                           after->get_length() - 1);
                int in = info->frame_in;
                int newOut
                    = limitClipOut(playlist, clipIndex, in, info->frame_count, requestedNewOut);
                emitClipExtendStatus(newOut, requestedNewOut, info->frame_out);
                if (newOut == info->frame_out && requestedNewOut > info->frame_out) {
                    // No space to extend; skip creating an undo command
                    return;
                }
                // Adjust filters.
                MLT.adjustClipFilters(*after,
                                      info->frame_in,
                                      info->frame_out,
                                      0,
                                      info->frame_out - newOut,
                                      0);
                after->set_in_and_out(in, newOut);
                resetRippleAll = false;
            } else {
                after->set_in_and_out(info->frame_in, info->frame_out);
            }
        }
    }
    QString xmlAfter = MLT.XML(after);
    m_updateCommand->setXmlAfter(xmlAfter);
    if (resetRippleAll)
        m_updateCommand->setRippleAllTracks(false);
    setSelection(); // clearing selection prevents a crash
    MAIN.undoStack()->push(m_updateCommand.release());
    if (previewPosition >= 0) {
        setPosition(previewPosition);
        MLT.refreshConsumer();
    }
}

/*!
    \qmlmethod int TimelineDock::addAudioTrack()
    \brief Appends a new audio track and returns its track index.
*/

int TimelineDock::addAudioTrack()
{
    if (m_selection.selectedTrack != -1)
        setSelection();
    MAIN.undoStack()->push(new Timeline::AddTrackCommand(m_model, false));
    return m_model.trackList().size() - 1;
}

/*!
    \qmlmethod int TimelineDock::addVideoTrack()
    \brief Appends a new video track and returns its track index.
*/

void TimelineDock::addKindTrack(const QString &kind)
{
    MAIN.undoStack()->beginMacro(kind == "effects" ? tr("Add effects track")
                                                   : tr("Add graphics track"));
    addVideoTrack(); // the new track is the top one, index 0
    MAIN.undoStack()->push(new Timeline::ChangeTrackKindCommand(m_model, 0, kind));
    MAIN.undoStack()->endMacro();
    setCurrentTrack(0);
}

void TimelineDock::setTrackKind(int trackIndex, const QString &kind)
{
    if (trackIndex < 0 || trackIndex >= m_model.trackList().size()
        || m_model.getTrackKind(trackIndex) == "audio" || m_model.getTrackKind(trackIndex) == kind)
        return;
    MAIN.undoStack()->push(new Timeline::ChangeTrackKindCommand(m_model, trackIndex, kind));
}

int TimelineDock::addVideoTrack()
{
    if (m_selection.selectedTrack != -1)
        setSelection();
    MAIN.undoStack()->push(new Timeline::AddTrackCommand(m_model, true));
    return 0;
}

/*!
    \qmlmethod void TimelineDock::alignSelectedClips()
    \brief Aligns selected clips to a common track using audio analysis.
*/

void TimelineDock::alignSelectedClips()
{
    auto selection = selectionUuids();
    saveAndClearSelection();
    AlignAudioDialog dialog(tr("Align To Reference Track"), &m_model, selection, this);
    dialog.exec();
    restoreSelection();
}

/*!
    \qmlmethod void TimelineDock::showAudioMixingAssistantDialog()
    \brief Shows the Audio Mixing Assistant wizard for leveling and ducking tracks.
*/

void TimelineDock::showAudioMixingAssistantDialog()
{
    AudioMixingAssistantDialog dialog(tr("Audio Mixing Assistant"), &m_model, this);
    dialog.exec();
}

void TimelineDock::applyCopiedFiltersToSelectdClips()
{
    QString xmlToUse = QGuiApplication::clipboard()->text();
    if (MLT.isMltXml(xmlToUse) && !xmlToUse.contains(kShotcutFiltersClipboard)) {
        // Patti'studio Paste Attributes: a clip copied with Ctrl+C. Take its effects.
        Mlt::Producer copied(MLT.profile(), "xml-string", xmlToUse.toUtf8().constData());
        if (!copied.is_valid() || copied.filter_count() == 0) {
            emit showStatusMessage(tr("The copied clip has no effects to paste."));
            return;
        }
        MLT.copyFilters(&copied, MLT.FILTER_INDEX_ALL);
        xmlToUse = MLT.filtersClipboardXML();
    }
    if (MLT.isMltXml(xmlToUse) && xmlToUse.contains(kShotcutFiltersClipboard)) {
        if (!Settings.proxyEnabled()) {
            ProxyManager::filterXML(xmlToUse, "");
        }
    } else {
        LOG_DEBUG() << "Unable to read copied filters" << xmlToUse;
        return;
    }
    Timeline::ApplyFiltersCommand *command = new Timeline::ApplyFiltersCommand(m_model, xmlToUse);
    foreach (auto i, m_selection.selectedClips) {
        if (!isBlank(i.y(), i.x()) && !isTransition(i.y(), i.x())) {
            command->addClip(i.y(), i.x());
        }
    }
    MAIN.undoStack()->push(command);
}

void TimelineDock::onShowFrame(const SharedFrame &frame)
{
    if (MLT.isMultitrack() && m_model.tractor()) {
        // Patti'studio (owner report: the window stutters while playing): a
        // 60 fps project redrew the timeline 60 times a second. While playing,
        // update it at most about 30 times a second; paused, every frame.
        if (!MLT.isPaused() && m_uiClock.isValid() && m_uiClock.elapsed() < 30)
            return;
        m_uiClock.start();
        m_model.updateTrackGains(frame.get_position());
        m_model.updateTrackAudioLevels(frame);
        if (m_ignoreNextPositionChange) {
            m_ignoreNextPositionChange = false;
        } else if (m_position != frame.get_position()) {
            m_position = qMin(frame.get_position(), m_model.tractor()->get_length());
            emit positionChanged(m_position);
        }
    }
}

void TimelineDock::onSeeked(int position)
{
    if (MLT.isMultitrack() && m_position != position) {
        m_position = qMin(position, m_model.tractor()->get_length());
        m_model.updateTrackGains(m_position);
        m_model.clearTrackAudioLevels();
        emit positionChanged(m_position);
    }
}

static bool isSystemClipboardValid(const QString &xml)
{
    return MLT.isMltXml(xml) && MAIN.isClipboardNewer() && !xml.contains(kShotcutFiltersClipboard);
}

/*!
    \qmlmethod void TimelineDock::append(int trackIndex)
    \brief Appends the current source clip to the track at \a trackIndex.
*/

void TimelineDock::append(int trackIndex)
{
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (MAIN.isSourceClipMyProject())
        return;

    // Use MLT XML on the clipboard if it exists and is newer than source clip.
    QString xmlToUse = QGuiApplication::clipboard()->text();
    if (isSystemClipboardValid(xmlToUse)) {
        if (!Settings.proxyEnabled()) {
            ProxyManager::filterXML(xmlToUse, "");
        }
    } else {
        xmlToUse.clear();
    }

    if (MLT.isSeekableClip() || MLT.savedProducer() || !xmlToUse.isEmpty()) {
        Mlt::Producer producer;
        if (xmlToUse.isEmpty()) {
            Mlt::Producer producer(MLT.isClip() ? MLT.producer() : MLT.savedProducer());
            if (MLT.isLiveProducer(&producer)) {
                LongUiTask::cancel();
                DurationDialog durationDialog(this);
                durationDialog.setDuration(MLT.profile().fps() * 5);
                if (durationDialog.exec() == QDialog::Accepted) {
                    producer.set_in_and_out(0, durationDialog.duration() - 1);
                } else {
                    return;
                }
            } else {
                ProxyManager::generateIfNotExists(producer);
            }
            xmlToUse = MLT.XML(&producer);
        } else {
            producer = Mlt::Producer(MLT.profile(), "xml-string", xmlToUse.toUtf8().constData());
        }
        if (xmlToUse.isEmpty()) {
            return;
        }

        // Insert multiple if the XML is a <tractor> with child <property name="shotcut">1</property>
        // No need to create a track in an empty timeline.
        // This can be a macro of QUndoCommands.
        if (producer.is_valid() && producer.type() == mlt_service_tractor_type
            && producer.get_int(kShotcutXmlProperty)) {
            Mlt::Tractor tractor(producer);
            Mlt::ClipInfo info;
            MAIN.undoStack()->beginMacro(tr("Append multiple to timeline"));
            Mlt::Controller::RefreshBlocker blocker;
            QMap<int, Timeline::GroupCommand *> groupCommands;
            QMap<int, int> groupClipCounts;

            // Loop over each source track
            for (int mltTrackIndex = 0; mltTrackIndex < tractor.count(); mltTrackIndex++) {
                QScopedPointer<Mlt::Producer> srcTrack(tractor.track(mltTrackIndex));
                if (srcTrack) {
                    const auto trackIndex = currentTrack() + mltTrackIndex;
                    addTrackIfNeeded(trackIndex, srcTrack.get());
                    PendingTransitionState pendingTransition;

                    // Insert the clips for this track
                    Mlt::Playlist playlist(*srcTrack);
                    for (int mltClipIndex = 0; mltClipIndex < playlist.count(); mltClipIndex++) {
                        if (!playlist.is_blank(mltClipIndex)) {
                            playlist.clip_info(mltClipIndex, &info);
                            if (isTransitionClipboardClip(info)) {
                                beginPendingTransition(pendingTransition, info);
                                continue;
                            }
                            Mlt::Producer clip(info.producer);
                            const bool matchesPendingRight
                                = matchesPendingTransitionRight(pendingTransition, clip);
                            applyTransitionAwareInOut(clip,
                                                      info,
                                                      matchesPendingRight,
                                                      pendingTransition.rightIn);
                            bool lastClip = mltTrackIndex == tractor.count() - 1
                                            && mltClipIndex == playlist.count() - 1;
                            MAIN.undoStack()->push(new Timeline::AppendCommand(m_model,
                                                                               trackIndex,
                                                                               MLT.XML(&clip),
                                                                               false,
                                                                               lastClip));

                            if (pendingTransition.duration > 0) {
                                const int rightClipIndex = clipCount(trackIndex) - 1;
                                const int leftClipIndex = rightClipIndex - 1;
                                if (matchesPendingRight && leftClipIndex >= 0 && rightClipIndex >= 0
                                    && !isBlank(trackIndex, leftClipIndex)
                                    && !isBlank(trackIndex, rightClipIndex)
                                    && !isTransition(trackIndex, leftClipIndex)
                                    && !isTransition(trackIndex, rightClipIndex)
                                    && m_model.addTransitionByTrimOutValid(trackIndex,
                                                                           leftClipIndex,
                                                                           -pendingTransition
                                                                                .duration)) {
                                    MAIN.undoStack()->push(
                                        new Timeline::AddTransitionByTrimOutCommand(m_model,
                                                                                    trackIndex,
                                                                                    leftClipIndex,
                                                                                    -pendingTransition
                                                                                         .duration,
                                                                                    0));
                                }
                                clearPendingTransition(pendingTransition);
                            }
                            // AppendCommand executed immediately; record group membership
                            if (info.cut && info.cut->property_exists(kShotcutGroupProperty)) {
                                int group = info.cut->get_int(kShotcutGroupProperty);
                                int clipIndex = clipCount(trackIndex) - 1;
                                if (clipIndex >= 0 && !isBlank(trackIndex, clipIndex)) {
                                    if (!groupCommands.contains(group))
                                        groupCommands[group] = new Timeline::GroupCommand(m_model);
                                    groupCommands[group]->addToGroup(trackIndex, clipIndex);
                                    groupClipCounts[group]++;
                                }
                            }
                        }
                    }
                }
            }
            // Push a GroupCommand for each copied group that has at least two clips.
            for (auto it = groupCommands.constBegin(); it != groupCommands.constEnd(); ++it) {
                if (groupClipCounts.value(it.key()) >= 2) {
                    MAIN.undoStack()->push(it.value());
                } else {
                    delete it.value();
                }
            }
            MAIN.undoStack()->endMacro();
            MLT.refreshConsumer();

        } else {
            if (m_model.trackList().size() == 0) {
                if (Settings.timelineAutoAddTracks())
                    addAudioTrack();
                addVideoTrack();
            }

            MAIN.undoStack()->push(new Timeline::AppendCommand(m_model, trackIndex, xmlToUse));
        }

        if (m_position < 0) {
            // This happens when pasting in a new session
            MAIN.openCut(new Mlt::Producer(m_model.tractor()));
        }
    } else if (!MLT.isSeekableClip()) {
        emitNonSeekableWarning();
    }
}

/*!
    \qmlmethod void TimelineDock::remove(int trackIndex, int clipIndex, bool ignoreTransition)
    \brief Removes the clip at (\a trackIndex, \a clipIndex) causing downstream clips to shift
    earlier by the clip duration (ripple).
    If \a ignoreTransition is \c true, adjacent transitions are not affected.
*/

void TimelineDock::remove(int trackIndex, int clipIndex, bool ignoreTransition)
{
    if (!m_model.trackList().count())
        return;
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (trackIndex < 0 || clipIndex < 0)
        return;

    if (!ignoreTransition && isTransition(trackIndex, clipIndex)) {
        MAIN.undoStack()->beginMacro(tr("Ripple delete transition"));
        auto info = m_model.getClipInfo(trackIndex, clipIndex);
        MAIN.undoStack()->push(
            new Timeline::RemoveCommand(m_model, m_markersModel, trackIndex, clipIndex));
        if (clipIndex > 0 && info->producer && info->producer->is_valid()) {
            // verify the clip after belongs to transition
            Mlt::Tractor transition(*info->producer);
            std::unique_ptr<Mlt::Producer> transitionClip(transition.track(1));
            auto neighborClip = producerForClip(trackIndex, clipIndex);
            if (neighborClip.is_valid() && transitionClip && neighborClip.same_clip(*transitionClip))
                MAIN.undoStack()->push(new Timeline::TrimClipInCommand(m_model,
                                                                       m_markersModel,
                                                                       trackIndex,
                                                                       clipIndex,
                                                                       -info->frame_count,
                                                                       true));
            // verify the clip before belongs to transition
            transitionClip.reset(transition.track(0));
            neighborClip = producerForClip(trackIndex, clipIndex - 1);
            if (neighborClip.is_valid() && transitionClip && neighborClip.same_clip(*transitionClip))
                MAIN.undoStack()->push(new Timeline::TrimClipOutCommand(m_model,
                                                                        m_markersModel,
                                                                        trackIndex,
                                                                        clipIndex - 1,
                                                                        -info->frame_count,
                                                                        true));
        }
        MAIN.undoStack()->endMacro();
    } else {
        Mlt::Producer clip = producerForClip(trackIndex, clipIndex);
        if (clip.is_valid()) {
            MAIN.undoStack()->push(
                new Timeline::RemoveCommand(m_model, m_markersModel, trackIndex, clipIndex));
        }
    }
}

/*!
    \qmlmethod void TimelineDock::lift(int trackIndex, int clipIndex, bool ignoreTransition)
    \brief Lifts (removes content from) the clip at (\a trackIndex, \a clipIndex),
    leaving a blank of the same duration. If \a ignoreTransition is \c true, adjacent
    transitions are not affected.
*/

void TimelineDock::lift(int trackIndex, int clipIndex, bool ignoreTransition)
{
    if (!m_model.trackList().count())
        return;
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (trackIndex < 0 || clipIndex < 0)
        return;

    if (!ignoreTransition && isTransition(trackIndex, clipIndex)) {
        MAIN.undoStack()->beginMacro(tr("Lift transition"));
        auto info = m_model.getClipInfo(trackIndex, clipIndex);
        if (clipIndex > 0 && clipIndex + 1 < m_model.rowCount(m_model.index(trackIndex))
            && info->producer && info->producer->is_valid()) {
            // verify the clip after belongs to transition
            Mlt::Tractor transition(*info->producer);
            std::unique_ptr<Mlt::Producer> transitionClip(transition.track(1));
            auto clipBefore = producerForClip(trackIndex, clipIndex - 1);
            auto clipAfter = producerForClip(trackIndex, clipIndex + 1);
            auto duration = info->frame_count;

            MAIN.undoStack()->push(new Timeline::LiftCommand(m_model, trackIndex, clipIndex));

            if (clipBefore.is_valid() && clipAfter.is_valid() && !clipBefore.is_blank()
                && !clipAfter.is_blank())
                duration /= 2;
            if (clipAfter.is_valid() && transitionClip && clipAfter.same_clip(*transitionClip))
                MAIN.undoStack()->push(
                    new Timeline::TrimClipInCommand(m_model,
                                                    m_markersModel,
                                                    trackIndex,
                                                    clipIndex + (clipBefore.is_blank() ? 0 : 1),
                                                    -duration,
                                                    false));
            // verify the clip before belongs to transition
            transitionClip.reset(transition.track(0));
            if (duration < info->frame_count)
                duration += info->frame_count % 2;
            if (clipBefore.is_valid() && transitionClip && clipBefore.same_clip(*transitionClip))
                MAIN.undoStack()->push(new Timeline::TrimClipOutCommand(m_model,
                                                                        m_markersModel,
                                                                        trackIndex,
                                                                        clipIndex - 1,
                                                                        -duration,
                                                                        false));
        } else {
            MAIN.undoStack()->push(new Timeline::LiftCommand(m_model, trackIndex, clipIndex));
        }
        MAIN.undoStack()->endMacro();
    } else {
        Mlt::Producer clip(producerForClip(trackIndex, clipIndex));
        if (clip.is_valid()) {
            if (clip.is_blank())
                return;
            MAIN.undoStack()->push(new Timeline::LiftCommand(m_model, trackIndex, clipIndex));
            setSelection();
        }
    }
}

/*!
    \qmlmethod bool TimelineDock::split(int trackIndex, int clipIndex, int position)
    \brief Splits the clip at (\a trackIndex, \a clipIndex) at the absolute timeline
    frame \a position. Returns \c true if the split was performed.
*/

void TimelineDock::setRazorTool(bool enabled)
{
    setToolMode(enabled ? RazorTool : SelectionTool);
}

void TimelineDock::setToolMode(int mode)
{
    if (m_toolMode == mode)
        return;
    const bool wasRazor = razorTool();
    m_toolMode = mode;
    if (wasRazor != razorTool())
        emit razorToolChanged(razorTool());
    emit toolModeChanged(mode);
    switch (mode) {
    case RazorTool:
        emit showStatusMessage(tr("Razor Tool: click a clip to cut it. Press V for the Selection Tool."));
        break;
    case HandTool:
        emit showStatusMessage(tr("Hand Tool: drag to scroll the timeline. Press V for the Selection Tool."));
        break;
    case ZoomTool:
        emit showStatusMessage(tr("Zoom Tool: click to zoom in, Alt+click to zoom out. Press V for the Selection Tool."));
        break;
    case RippleTool:
        emit showStatusMessage(tr("Ripple Edit: drag a clip edge; later clips move with it."));
        break;
    case RollingTool:
        emit showStatusMessage(tr("Rolling Edit: drag a cut; both clips change, nothing moves."));
        break;
    case SlideTool:
        emit showStatusMessage(tr("Slide: drag a clip; its neighbours get longer or shorter to fit."));
        break;
    case SlipTool:
        emit showStatusMessage(tr("Slip: drag a clip to change which part of the source it shows."));
        break;
    case TrackSelectTool:
        emit showStatusMessage(tr("Track Select Forward: click selects to the end; Shift+click: one track."));
        break;
    default:
        break;
    }
}

int TimelineDock::slideClamp(int trackIndex, int clipIndex, int delta)
{
    if (isTrackLocked(trackIndex))
        return 0;
    return m_model.slideClamp(trackIndex, clipIndex, delta);
}

bool TimelineDock::slideClip(int trackIndex, int clipIndex, int delta)
{
    if (!m_model.trackList().count() || trackIndex < 0 || clipIndex < 0 || delta == 0)
        return false;
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return false;
    }
    delta = m_model.slideClamp(trackIndex, clipIndex, delta);
    if (delta == 0) {
        emit showStatusMessage(tr("Slide: the clip needs room in its neighbours (no transitions, spare media)."));
        return false;
    }
    setSelection(); // Avoid filter views becoming out of sync
    MAIN.undoStack()->push(new Timeline::SlideCommand(m_model, trackIndex, clipIndex, delta));
    return true;
}

bool TimelineDock::slipClip(int trackIndex, int clipIndex, int delta)
{
    if (!m_model.trackList().count() || trackIndex < 0 || clipIndex < 0 || delta == 0)
        return false;
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return false;
    }
    if (isBlank(trackIndex, clipIndex) || isTransition(trackIndex, clipIndex))
        return false;
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info)
        return false;
    // Clamp to the source media so the undo step matches what happens.
    delta = qBound(-info->frame_in, delta, info->length - 1 - info->frame_out);
    if (delta == 0) {
        emit showStatusMessage(tr("Slip: the clip already uses all of its source media."));
        return false;
    }
    MAIN.undoStack()->push(new Timeline::SlipCommand(m_model, trackIndex, clipIndex, delta));
    return true;
}

bool TimelineDock::split(int trackIndex, int clipIndex, int position)
{
    if (!m_model.trackList().count() || trackIndex < 0 || clipIndex < 0)
        return false;
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return false;
    }
    if (isBlank(trackIndex, clipIndex))
        return false;
    if (isTransition(trackIndex, clipIndex)) {
        emit showStatusMessage(tr("You cannot split a transition."));
        return false;
    }
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info || position <= info->start || position >= info->start + info->frame_count)
        return false;
    setSelection(); // Avoid filter views becoming out of sync
    std::vector<int> tracks{trackIndex};
    std::vector<int> clips{clipIndex};
    MAIN.undoStack()->push(new Timeline::SplitCommand(m_model, tracks, clips, position));
    return true;
}

/*!
    \qmlmethod void TimelineDock::removeSelection(bool withCopy)
    \brief Removes all selected clips. If \a withCopy is \c true, the clips are
    copied to the clipboard before removal (cut).
*/

void TimelineDock::removeSelection(bool withCopy)
{
    if (isTrackLocked(currentTrack())) {
        emit warnTrackLocked(currentTrack());
        return;
    }
    if (selection().isEmpty())
        selectClipUnderPlayhead();
    if (selection().isEmpty() || currentTrack() < 0)
        return;

    // Cut
    if (withCopy) {
        auto clip = selection().first();
        copy(clip.y(), clip.x());
        if (selection().size() < 2) {
            remove(clip.y(), clip.x(), false);
            return;
        }
    }

    // Ripple delete
    int n = selection().size();
    if (n > 1) {
        if (withCopy)
            MAIN.undoStack()->beginMacro(tr("Cut %1 from timeline").arg(n));
        else
            MAIN.undoStack()->beginMacro(tr("Remove %1 from timeline").arg(n));
    }
    int trackIndex, clipIndex;
    for (const auto &uuid : selectionUuids()) {
        m_model.findClipByUuid(uuid, trackIndex, clipIndex);
        remove(trackIndex, clipIndex, n > 1);
    }
    if (n > 1)
        MAIN.undoStack()->endMacro();
}

// Patti'studio: both the Gaming panel and the clip menu use these tools.
void TimelineDock::cutOutCharacter()
{
    const auto clips = selection();
    if (!isMultitrackValid() || clips.size() != 1 || clips.first().y() < 0
        || clips.first().y() >= m_model.trackList().size()
        || m_model.trackList().at(clips.first().y()).type != VideoTrackType
        || isTrackLocked(clips.first().y())) {
        emit showStatusMessage(tr("Select one unlocked video clip first."));
        return;
    }
    const int track = clips.first().y(), clip = clips.first().x();
    if (clip < 0 || clip >= clipCount(track) || isBlank(track, clip) || isTransition(track, clip)) {
        emit showStatusMessage(tr("Select a video clip, outside any transition."));
        return;
    }
    CharacterCutout::start(this, track, clip);
}

void TimelineDock::regionMask()
{
    if (auto existing = findChild<QDialog *>("maskRange")) {
        existing->raise();
        existing->activateWindow();
        return;
    }
    auto tool = new QDialog(this, Qt::Tool);
    tool->setAttribute(Qt::WA_DeleteOnClose);
    tool->setObjectName("maskRange");
    tool->setWindowTitle(tr("Region Mask"));
    auto layout = new QVBoxLayout(tool);
    auto hint = new QLabel(tr("Select a video clip and move the playhead to the first frame."));
    layout->addWidget(hint);
    auto row = new QHBoxLayout;
    auto start = new QPushButton(tr("1. Set Start"));
    auto end = new QPushButton(tr("2. Set End and Draw"));
    end->setEnabled(false);
    row->addWidget(start);
    row->addWidget(end);
    layout->addLayout(row);
    struct Range { QUuid id; int first, last, in, duration; };
    auto range = std::make_shared<Range>();
    connect(start, &QPushButton::clicked, tool, [this, range, hint, end] {
        end->setEnabled(false);
        const auto clips = selection();
        if (!isMultitrackValid() || clips.size() != 1) {
            hint->setText(tr("Select one video clip."));
            return;
        }
        const int track = clips.first().y(), clip = clips.first().x();
        if (track < 0 || track >= m_model.trackList().size() || isTrackLocked(track)
            || m_model.trackList().at(track).type != VideoTrackType || clip < 0
            || clip >= clipCount(track) || isTransition(track, clip) || isBlank(track, clip)
            || clipIndexAtPosition(track, position()) != clip) {
            hint->setText(tr("Place the playhead inside the selected unlocked video clip."));
            return;
        }
        auto info = m_model.getClipInfo(track, clip);
        if (!info || !info->producer)
            return;
        range->id = MLT.ensureHasUuid(*info->producer);
        range->first = position() - info->start;
        range->in = info->frame_in;
        range->duration = info->frame_count;
        hint->setText(tr("Start %1 s. Move to the last frame of this clip or earlier.")
                          .arg(position() / MLT.profile().fps(), 0, 'f', 3));
        end->setEnabled(true);
    });
    connect(end, &QPushButton::clicked, tool, [this, range, hint, tool] {
        int track = -1, clip = -1;
        auto info = isMultitrackValid() ? m_model.findClipByUuid(range->id, track, clip) : nullptr;
        if (!info || !info->producer || info->frame_in != range->in || info->frame_count != range->duration
            || isTrackLocked(track) || m_model.trackList().at(track).type != VideoTrackType) {
            hint->setText(tr("Clip changed or locked. Set the start again."));
            return;
        }
        range->last = position() - info->start;
        if (range->last < range->first || range->last >= range->duration) {
            hint->setText(tr("Set the end inside the same clip at or after the start."));
            return;
        }
        const auto original = MLT.XML(info->producer);
        Mlt::Producer copy(MLT.profile(), "xml-string", original.toUtf8().constData());
        Mlt::Filter mask(MLT.profile(), "frei0r.alphaspot");
        if (!mask.is_valid() || !copy.is_valid() || copy.filter_count() != info->producer->filter_count()) {
            hint->setText(tr("Unable to load the clip or mask filter."));
            return;
        }
        const int first = range->in + range->first, last = range->in + range->last;
        const int count = last - first + 1;
        const auto size = QSize(MLT.profile().width(), MLT.profile().height()).scaled(1280, 800, Qt::KeepAspectRatio);
        copy.set_in_and_out(0, copy.get_length() - 1);
        RegionMaskDialog dialog(count, [&](int n) {
            return MLT.image(copy, first + n, size.width(), size.height());
        }, tool);
        if (dialog.canvas->frame.isNull()) {
            hint->setText(tr("Could not read the selected frame."));
            return;
        }
        if (dialog.exec() != QDialog::Accepted)
            return;
        const bool erase = dialog.canvas->erase;
        if (erase && (last == 0 || (clip && isTransition(track, clip - 1))
                      || (clip + 1 < clipCount(track) && isTransition(track, clip + 1)))) {
            hint->setText(tr("Erase needs a nonzero end frame and a clip without overlapping transitions."));
            return;
        }
        const auto r = dialog.canvas->region;
        const double params[] = {dialog.canvas->ellipse ? 1. / 3 : 0., r.center().x(), r.center().y(),
                                 r.width() / 2, r.height() / 2, .5, 0., 0., 1., erase ? 1. : .5};
        for (int i = 0; i < 10; ++i)
            mask.set(QByteArray::number(i).constData(), params[i]);
        mask.set_in_and_out(first, last);
        mask.set(kShotcutFilterProperty, "frei0r.alphaspot");
        mask.set(kShotcutHashProperty, QUuid::createUuid().toByteArray().constData());
        const int in = erase ? range->in : first;
        const int out = erase ? range->in + range->duration - 1 : last;
        if (copy.set_in_and_out(in, out) || copy.get_in() != in || copy.get_out() != out
            || copy.attach(mask)) {
            hint->setText(tr("Cannot apply the mask to this clip."));
            return;
        }
        if (!erase) {
            copy.set(kShotcutGroupProperty, 0);
            copy.set(kPlaylistIndexProperty, 0);
            copy.set("audio_index", -1);
            copy.set("astream", -1);
            copy.set(kShotcutCaptionProperty, tr("Masked region").toUtf8().constData());
        }
        const auto xml = MLT.XML(&copy);
        // XML copies have new internal UUIDs. Validate the trim and effects, not the old ID.
        Mlt::Producer check(MLT.profile(), "xml-string", xml.toUtf8().constData());
        if (xml.isEmpty() || !check.is_valid() || check.get_in() != in || check.get_out() != out
            || check.filter_count() != copy.filter_count()) {
            hint->setText(tr("Could not preserve the clip and its effects. Timeline unchanged."));
            return;
        }
        if (erase) {
            setSelection();
            auto cmd = new Timeline::UpdateCommand(*this, track, clip, info->start);
            cmd->setXmlAfter(xml);
            cmd->setRipple(false);
            cmd->setRippleAllTracks(false);
            MAIN.undoStack()->push(cmd);
            const int updated = clipIndexAtPosition(track, info->start);
            auto result = m_model.getClipInfo(track, updated);
            if (!result || !result->producer || result->start != info->start
                || result->frame_count != range->duration || result->frame_in != in
                || result->producer->filter_count() != check.filter_count()) {
                MAIN.undoStack()->undo();
                hint->setText(tr("Could not erase the area. Timeline restored."));
                return;
            }
            setSelection({QPoint(updated, track)});
        } else {
            setSelection();
            const int at = info->start + range->first;
            MAIN.undoStack()->beginMacro(tr("Copy masked area"));
            const int placed = addVideoTrack();
            MAIN.undoStack()->push(new Timeline::OverwriteCommand(m_model, placed, at, xml, false));
            const int placedIndex = clipIndexAtPosition(placed, at);
            auto result = m_model.getClipInfo(placed, placedIndex);
            MAIN.undoStack()->endMacro();
            if (!result || !result->producer || result->start != at || result->frame_count != count
                || result->frame_in != first || result->producer->filter_count() != check.filter_count()) {
                MAIN.undoStack()->undo();
                hint->setText(tr("Could not place the masked clip."));
                return;
            }
            setSelection({QPoint(placedIndex, placed)});
        }
        MLT.refreshConsumer();
        tool->accept();
        emit showStatusMessage(erase ? tr("Area erased for the marked frames. Undo to restore.")
                                     : tr("Masked area copied above the source. Move it using Properties."));
    });
    tool->show();
}


// Patti'studio: assemble selects on fresh tracks. Never write over an existing edit.
void TimelineDock::chooseSavedCuts()
{
    auto media = MAIN.playlistDock();
    const auto choices = media->chooseSavedCuts(this, false);
    if (choices.isEmpty())
        return;
    auto list = media->model()->playlist();
    if (!list || !isMultitrackValid()) {
        emit showStatusMessage(tr("Open a timeline to add these cuts."));
        return;
    }
    struct Part { QString xml; bool audio; int frames; };
    QList<Part> parts;
    bool video = false, audio = false;
    for (const auto &choice : choices) {
        std::unique_ptr<Mlt::ClipInfo> info(list->clip_info(choice.row));
        if (!info || !info->producer || !info->producer->is_valid()
            || info->frame_in != choice.first || info->frame_out != choice.last
            || MLT.uuid(*info->producer) != choice.uuid) {
            emit showStatusMessage(tr("Media changed. Choose your cuts again."));
            return;
        }
        const auto original = MLT.XML(info->producer);
        Mlt::Producer p(MLT.profile(), "xml-string", original.toUtf8().constData());
        if (!p.is_valid() || p.set_in_and_out(choice.first, choice.last)
            || p.get_in() != choice.first || p.get_out() != choice.last
            || p.filter_count() != info->producer->filter_count()) {
            emit showStatusMessage(tr("Could not restore a saved cut. Timeline unchanged."));
            return;
        }
        MLT.setUuid(p, QUuid::createUuid());
        p.set(kShotcutGroupProperty, 0);
        p.set(kPlaylistIndexProperty, choice.row + 1);
        auto xml = MLT.XML(&p);
        if (xml.isEmpty()) {
            emit showStatusMessage(tr("Could not read the cut. Timeline unchanged."));
            return;
        }
        parts << Part{xml, choice.audio, info->frame_count};
        audio |= choice.audio;
        video |= !choice.audio;
    }
    auto stack = MAIN.undoStack();
    const int start = qMax(0, position());
    stack->beginMacro(tr("Add saved cuts"));
    const int v = video ? addVideoTrack() : -1;
    const int a = audio ? addAudioTrack() : -1;
    QList<QPoint> selected;
    int cursor = start;
    for (const auto &part : std::as_const(parts)) {
        const int track = part.audio ? a : v;
        stack->push(new Timeline::OverwriteCommand(m_model, track, cursor, part.xml, false));
        const int index = clipIndexAtPosition(track, cursor);
        if (index < 0 || isBlank(track, index)) {
            stack->endMacro();
            stack->undo();
            emit showStatusMessage(tr("Could not place the cuts. Timeline unchanged."));
            return;
        }
        selected << QPoint(index, track);
        cursor += part.frames;
    }
    stack->endMacro();
    setPosition(start);
    setSelection(selected);
    emit showStatusMessage(tr("%1 saved cuts added.").arg(parts.size()));
}

// Patti'studio: copy in playback order and lift in reverse index order.
void TimelineDock::moveToSavedCuts(bool all, bool copyOnly)
{
    const auto selected = selection();
    QList<QPoint> remove;
    QMultiMap<int, PlaylistDock::SavedCut> clips;
    for (int track = 0; track < m_model.trackList().size(); ++track) {
        const int count = m_model.rowCount(m_model.index(track));
        for (int i = 0; i < count; ++i) {
            if ((!all && !selected.contains(QPoint(i, track))) || isBlank(track, i))
                continue;
            if (!copyOnly && isTrackLocked(track)) {
                emit warnTrackLocked(track);
                return;
            }
            if (isTransition(track, i) || (i && isTransition(track, i - 1))
                || (i + 1 < count && isTransition(track, i + 1))) {
                emit showStatusMessage(tr("Remove overlapping transitions before moving these cuts."));
                return;
            }
            auto info = m_model.getClipInfo(track, i);
            if (!info || !info->producer || !info->producer->is_valid()) {
                emit showStatusMessage(tr("Cannot read a clip. Timeline unchanged."));
                return;
            }
            const auto xml = MLT.XML(info->producer);
            Mlt::Producer copy(MLT.profile(), "xml-string", xml.toUtf8().constData());
            if (!copy.is_valid() || copy.filter_count() != info->producer->filter_count()
                || copy.set_in_and_out(info->frame_in, info->frame_out)
                || copy.get_in() != info->frame_in || copy.get_out() != info->frame_out) {
                emit showStatusMessage(tr("Cannot preserve this cut. Timeline unchanged."));
                return;
            }
            copy.set(kPlaylistIndexProperty, 0);
            copy.set("shotcut:savedAudio", int(m_model.trackList().at(track).type == AudioTrackType));
            auto title = QString::fromUtf8(copy.get(kShotcutCaptionProperty));
            if (title.isEmpty())
                title = QFileInfo(ProxyManager::resource(copy)).fileName();
            copy.set(kShotcutCaptionProperty, title.toUtf8().constData());
            copy.set(kShotcutBinsProperty, "Saved Cuts");
            MLT.setUuid(copy, QUuid::createUuid());
            const auto trimmed = MLT.XML(&copy);
            if (trimmed.isEmpty()) {
                emit showStatusMessage(tr("Cannot save this clip. Timeline unchanged."));
                return;
            }
            clips.insert(info->start, PlaylistDock::SavedCut{trimmed, info->frame_in,
                                                            info->frame_out, copy.filter_count()});
            remove.append(QPoint(i, track));
        }
    }
    if (clips.isEmpty()) {
        emit showStatusMessage(tr("Select timeline clips first."));
        return;
    }
    auto stack = MAIN.undoStack();
    stack->beginMacro(copyOnly ? tr("Copy clips to Saved Cuts") : tr("Move clips to Saved Cuts"));
    const bool saved = MAIN.playlistDock()->appendSavedCuts(clips.values());
    if (saved && !copyOnly) {
        while (!remove.isEmpty()) {
            const auto pos = remove.takeLast();
            lift(pos.y(), pos.x(), true);
        }
    }
    stack->endMacro();
    if (!saved) {
        stack->undo();
        emit showStatusMessage(tr("Could not verify the saved cuts. Timeline unchanged."));
    } else if (copyOnly) {
        emit showStatusMessage(tr("%1 clips copied to Media > Saved Cuts.").arg(clips.size()));
    } else {
        if (all)
            setPosition(0);
        emit showStatusMessage(tr("%1 clips moved to Media > Saved Cuts.").arg(clips.size()));
    }
}

/*!
    \qmlmethod void TimelineDock::liftSelection()
    \brief Removes all selected clips, replacing them with blanks.
*/

void TimelineDock::liftSelection()
{
    if (isTrackLocked(currentTrack())) {
        emit warnTrackLocked(currentTrack());
        return;
    }
    if (selection().isEmpty())
        selectClipUnderPlayhead();
    if (selection().isEmpty())
        return;
    int n = selection().size();
    if (n > 1)
        MAIN.undoStack()->beginMacro(tr("Lift %1 from timeline").arg(n));
    int trackIndex, clipIndex;
    for (const auto &uuid : selectionUuids()) {
        m_model.findClipByUuid(uuid, trackIndex, clipIndex);
        lift(trackIndex, clipIndex, n > 1);
    }
    if (n > 1)
        MAIN.undoStack()->endMacro();
}

/*!
    \qmlmethod void TimelineDock::incrementCurrentTrack(int by)
    \brief Moves the current track focus up or down by \a by tracks.
*/

void TimelineDock::incrementCurrentTrack(int by)
{
    int newTrack = currentTrack();
    if (by < 0)
        newTrack = qMax(0, newTrack + by);
    else
        newTrack = qMin(m_model.trackList().size() - 1, newTrack + by);
    setCurrentTrack(newTrack);
}

/*!
    \qmlmethod void TimelineDock::selectTrackHead(int trackIndex)
    \brief Selects the track and its header of the track at \a trackIndex.
*/

void TimelineDock::selectTrackHead(int trackIndex)
{
    if (trackIndex >= 0) {
        setSelection(QList<QPoint>(), trackIndex);
    }
}

/*!
    \qmlmethod void TimelineDock::selectMultitrack()
    \brief Selects the timeline output, deselecting any clips.
*/

void TimelineDock::selectMultitrack()
{
    setSelection(QList<QPoint>(), -1, true);
}

template<typename T>
static void insertSorted(std::vector<T> &vec, T const &item)
{
    vec.insert(std::upper_bound(vec.begin(), vec.end(), item), item);
}

/*!
    \qmlmethod void TimelineDock::copy(int trackIndex, int clipIndex)
    \brief Copies the clip at (\a trackIndex, \a clipIndex) to the clipboard.
*/

void TimelineDock::copy(int trackIndex, int clipIndex)
{
    auto selected = selection();
    if (selected.size() < 2) {
        if (trackIndex < 0)
            trackIndex = currentTrack();
        if (clipIndex < 0)
            clipIndex = clipIndexAtPlayhead(trackIndex);
        Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
        auto info = m_model.getClipInfo(trackIndex, clipIndex);
        if (info) {
            QString xml = MLT.XML(info->producer);
            Mlt::Producer p(MLT.profile(), "xml-string", xml.toUtf8().constData());
            p.set_speed(0);
            p.seek(info->frame_in);
            p.set_in_and_out(info->frame_in, info->frame_out);
            MLT.setSavedProducer(&p);
            QGuiApplication::clipboard()->setText(MLT.XML(&p));
            emit clipCopied();
        }
    } else {
        // Determine the track indices
        auto minY = std::numeric_limits<int>::max();
        auto maxY = -1;
        auto minStart = std::numeric_limits<int>::max();
        for (auto &a : selected) {
            minY = std::min(minY, a.y());
            maxY = std::max(maxY, a.y());
            auto info = m_model.getClipInfo(a.y(), a.x());
            if (info)
                minStart = std::min(minStart, info->start);
        }
        // Count how many selected clips belong to each group (only copy group
        // membership when at least two members of the same group are selected).
        QMap<int, int> groupCounts;
        for (auto &a : selected) {
            auto clipInfo = m_model.getClipInfo(a.y(), a.x());
            if (clipInfo && clipInfo->cut && clipInfo->cut->property_exists(kShotcutGroupProperty)) {
                groupCounts[clipInfo->cut->get_int(kShotcutGroupProperty)]++;
            }
        }
        // Create the tracks
        Mlt::Tractor tractor(MLT.profile());
        tractor.set(kShotcutXmlProperty, 1);
        for (int trackIndex = minY, i = 0; trackIndex <= maxY; trackIndex++, i++) {
            Mlt::Playlist playlist(MLT.profile());
            if (m_model.trackList()[trackIndex].type == AudioTrackType) {
                playlist.set("hide", 1);
                playlist.set(kAudioTrackProperty, 1);
            } else {
                playlist.set(kVideoTrackProperty, 1);
            }
            tractor.set_track(playlist, i);

            // Sort all the clips on this track
            std::vector<int> clipIndices;
            for (auto &a : selected) {
                if (a.y() == trackIndex) {
                    clipIndices.insert(std::upper_bound(clipIndices.begin(),
                                                        clipIndices.end(),
                                                        a.x()),
                                       a.x());
                }
            }

            // Add the clips to the tracks
            if (clipIndices.size() > 0) {
                int prevEnd = minStart;
                auto mlt_index = m_model.trackList()[trackIndex].mlt_index;
                QScopedPointer<Mlt::Producer> sourceTrack(m_model.tractor()->track(mlt_index));
                if (sourceTrack) {
                    Mlt::Playlist sourcePlaylist(*sourceTrack);
                    Mlt::ClipInfo info;
                    for (auto clipIndex : clipIndices) {
                        sourcePlaylist.clip_info(clipIndex, &info);
                        playlist.blank(info.start - prevEnd - 1);
                        playlist.append(*info.producer, info.frame_in, info.frame_out);
                        // Carry the group property onto the new playlist entry's cut
                        // so it is serialised into the clipboard XML.
                        if (info.cut && info.cut->property_exists(kShotcutGroupProperty)) {
                            int group = info.cut->get_int(kShotcutGroupProperty);
                            if (groupCounts.value(group) >= 2) {
                                QScopedPointer<Mlt::Producer> newCut(
                                    playlist.get_clip(playlist.count() - 1));
                                if (newCut)
                                    newCut->set(kShotcutGroupProperty, group);
                            }
                        }
                        prevEnd = info.start + info.frame_count;
                    }
                }
            }
        }
        // Put XML in clipboard
        QGuiApplication::clipboard()->setText(MLT.XML(&tractor));
    }
}

void TimelineDock::emitSelectedFromSelection()
{
    if (!m_model.trackList().count()) {
        if (m_model.tractor())
            selectMultitrack();
        else
            emit selected(nullptr);
        return;
    }

    for (auto &clip : selection()) {
        // We need to set these special properties so time-based filters
        // can get information about the cut while still applying filters
        // to the cut parent.
        int trackIndex = clip.y();
        int clipIndex = clip.x();
        auto info = m_model.getClipInfo(trackIndex, clipIndex);
        if (!info)
            continue;
        auto info2 = m_model.getClipInfo(trackIndex, clipIndex - 1);
        if (info2 && info2->producer && info2->producer->is_valid()
            && info2->producer->get(kShotcutTransitionProperty)) {
            // Factor in a transition left of the clip.
            info->producer->set(kFilterInProperty, info->frame_in - info2->frame_count);
            info->producer->set(kPlaylistStartProperty, info2->start);
        } else {
            info->producer->set(kFilterInProperty, info->frame_in);
            info->producer->set(kPlaylistStartProperty, info->start);
        }
        info2 = m_model.getClipInfo(trackIndex, clipIndex + 1);
        if (info2 && info2->producer && info2->producer->is_valid()
            && info2->producer->get(kShotcutTransitionProperty)) {
            // Factor in a transition right of the clip.
            info->producer->set(kFilterOutProperty, info->frame_out + info2->frame_count);
        } else {
            info->producer->set(kFilterOutProperty, info->frame_out);
        }
        info->producer
            ->set(kMultitrackItemProperty,
                  QStringLiteral("%1:%2").arg(clipIndex).arg(trackIndex).toLatin1().constData());
    }

    if (selection().size() > 1 || nothingIsSelected()) {
        emit selected(nullptr);
        return;
    }

    if (selection().isEmpty() && m_selection.selectedTrack > -1
        && m_selection.selectedTrack < m_model.trackList().count()) {
        int i = m_model.trackList().at(m_selection.selectedTrack).mlt_index;
        std::unique_ptr<Mlt::Producer> producer(m_model.tractor()->track(i));
        if (producer && producer->is_valid()) {
            producer->set(kTrackIndexProperty, m_selection.selectedTrack);
            emit selected(producer.get());
        }
        return;
    }

    if (selection().isEmpty() && m_selection.isMultitrackSelected) {
        emit multitrackSelected();
        emit selected(m_model.tractor());
        return;
    }

    int trackIndex = selection().isEmpty() ? currentTrack() : selection().first().y();
    int clipIndex = selection().isEmpty() ? 0 : selection().first().x();
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (info && info->producer && info->producer->is_valid()) {
        m_updateCommand.reset(
            new Timeline::UpdateCommand(*this, trackIndex, clipIndex, info->start));
        m_ignoreNextPositionChange = true;
        emit selected(info->producer);
    }

    m_model.tractor()->set(kFilterInProperty, 0);
    m_model.tractor()->set(kFilterOutProperty, m_model.tractor()->get_length() - 1);
}

void TimelineDock::remakeAudioLevels(int trackIndex, int clipIndex, bool force)
{
    if (Settings.timelineShowWaveforms()) {
        QModelIndex modelIndex = m_model.index(clipIndex, 0, m_model.index(trackIndex));
        auto info = m_model.getClipInfo(trackIndex, clipIndex);
        if (info)
            AudioLevelsTask::start(*info->producer, &m_model, modelIndex, force);
    }
}

void TimelineDock::commitTrimCommand()
{
    if (m_trimCommand && (m_trimDelta || m_transitionDelta)) {
        if (m_undoHelper)
            m_trimCommand->setUndoHelper(m_undoHelper.release());
        MAIN.undoStack()->push(m_trimCommand.release());
    }
    m_trimDelta = 0;
    m_transitionDelta = 0;
    emit trimEnded();
}

void TimelineDock::onRowsInserted(const QModelIndex &parent, int first, int last)
{
    // Adjust selected clips for changed indices.
    if (-1 == m_selection.selectedTrack) {
        QList<QPoint> newSelection;
        int n = last - first + 1;
        if (parent.isValid()) {
            foreach (auto i, m_selection.selectedClips) {
                if (parent.row() != i.y()) {
                    newSelection << QPoint(i.x(), i.y());
                    continue;
                }
                if (i.x() < first)
                    newSelection << QPoint(i.x(), parent.row());
                else
                    newSelection << QPoint(i.x() + n, parent.row());
            }
        } else {
            foreach (auto i, m_selection.selectedClips) {
                if (i.y() < first)
                    newSelection << QPoint(i.x(), i.y());
                else
                    newSelection << QPoint(i.x(), i.y() + n);
            }
        }
        setSelection(newSelection);
        if (!parent.isValid())
            model()->reload(true);
    }
}

void TimelineDock::onRowsRemoved(const QModelIndex &parent, int first, int last)
{
    Q_UNUSED(parent)
    // Adjust selected clips for changed indices.
    if (-1 == m_selection.selectedTrack) {
        QList<QPoint> newSelection;
        int n = last - first + 1;
        if (parent.isValid()) {
            foreach (auto i, m_selection.selectedClips) {
                if (parent.row() != i.y()) {
                    newSelection << QPoint(i.x(), i.y());
                    continue;
                }
                if (i.x() < first)
                    newSelection << QPoint(i.x(), parent.row());
                else if (i.x() > last)
                    newSelection << QPoint(i.x() - n, parent.row());
            }
        } else {
            foreach (auto i, m_selection.selectedClips) {
                if (i.y() < first)
                    newSelection << QPoint(i.x(), i.y());
                else if (i.y() > last)
                    newSelection << QPoint(i.x(), i.y() - n);
            }
        }
        setSelection(newSelection);
        if (!parent.isValid())
            model()->reload(true);
    }
}

void TimelineDock::onRowsMoved(
    const QModelIndex &parent, int start, int end, const QModelIndex &destination, int row)
{
    Q_UNUSED(parent)
    Q_UNUSED(start)
    Q_UNUSED(end)
    Q_UNUSED(destination)
    Q_UNUSED(row)
    // Workaround issue in timeline qml that clip selection becomes inconsistent with the model
    // Clear the selection and reload the model to trigger reset of the selected clips in the UI
    QList<QPoint> newSelection;
    setSelection(newSelection);
}

/*!
    \qmlmethod void TimelineDock::detachAudio(int trackIndex, int clipIndex)
    \brief Detaches the audio of the clip at (\a trackIndex, \a clipIndex) to an audio track.
*/

void TimelineDock::detachAudio(int trackIndex, int clipIndex)
{
    if (!m_model.trackList().count())
        return;
    Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (info && info->producer && info->producer->is_valid() && !info->producer->is_blank()
        && info->producer->get("audio_index") && info->producer->get_int("audio_index") >= 0) {
        if (!info->producer->property_exists(kDefaultAudioIndexProperty)) {
            info->producer->set(kDefaultAudioIndexProperty, info->producer->get_int("audio_index"));
        }
        Mlt::Producer clip(MLT.profile(),
                           "xml-string",
                           MLT.XML(info->producer).toUtf8().constData());
        clip.set_in_and_out(info->frame_in, info->frame_out);
        MAIN.undoStack()->push(new Timeline::DetachAudioCommand(*this,
                                                                trackIndex,
                                                                clipIndex,
                                                                info->start,
                                                                MLT.XML(&clip)));
    }
}

/*!
    \qmlmethod void TimelineDock::selectAll()
    \brief Selects all clips on all tracks.
*/

void TimelineDock::selectAll()
{
    QList<QPoint> selection;
    for (int y = 0; y < m_model.rowCount(); y++) {
        for (int x = 0; x < m_model.rowCount(m_model.index(y)); x++) {
            if (!isBlank(y, x) && !isTrackLocked(y))
                selection << QPoint(x, y);
        }
    }
    setSelection(selection);
}

/*!
    \qmlmethod void TimelineDock::selectForward(int trackIndex, int position, bool allTracks)
    \brief Patti'studio Track Select Forward Tool: selects every clip that starts at
    or after frame \a position, on all unlocked tracks or only on \a trackIndex.
*/

void TimelineDock::selectForward(int trackIndex, int position, bool allTracks)
{
    QList<QPoint> selection;
    for (int y = 0; y < m_model.rowCount(); y++) {
        if ((!allTracks && y != trackIndex) || isTrackLocked(y))
            continue;
        const auto trackModelIndex = m_model.index(y);
        for (int x = 0; x < m_model.rowCount(trackModelIndex); x++) {
            if (isBlank(y, x))
                continue;
            const int start = m_model.data(m_model.index(x, 0, trackModelIndex), MultitrackModel::StartRole).toInt();
            if (start >= position)
                selection << QPoint(x, y);
        }
    }
    setSelection(selection, trackIndex);
}

/*!
    \qmlmethod void TimelineDock::selectAllOnCurrentTrack()
    \brief Selects all clips on the current track.
*/

void TimelineDock::selectAllOnCurrentTrack()
{
    int y = currentTrack();
    QList<QPoint> selection;
    if (y > -1 && y < m_model.rowCount()) {
        for (int x = 0; x < m_model.rowCount(m_model.index(y)); x++) {
            if (!isBlank(y, x) && !isTrackLocked(y))
                selection << QPoint(x, y);
        }
    }
    setSelection(selection);
}

void TimelineDock::onProducerModified()
{
    // The clip name may have changed.
    emitSelectedChanged(QVector<int>() << MultitrackModel::NameRole << MultitrackModel::CommentRole);
}

/*!
    \qmlmethod void TimelineDock::replace(int trackIndex, int clipIndex, string xml)
    \brief Replaces the clip at (\a trackIndex, \a clipIndex) with the producer described by \a xml.
    If \a xml is empty, uses the current source clip.
*/

void TimelineDock::replace(int trackIndex, int clipIndex, const QString &xml)
{
    if (xml.isEmpty() && !MLT.isClip() && !MLT.savedProducer()) {
        emit showStatusMessage(tr("There is nothing in the Source player."));
        return;
    }
    if (!m_model.trackList().count() || MAIN.isSourceClipMyProject())
        return;
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (clipIndex < 0)
        clipIndex = clipIndexAtPlayhead(trackIndex);
    Mlt::Producer producer(producerForClip(trackIndex, clipIndex));
    if (producer.is_valid() && producer.type() == mlt_service_tractor_type) {
        emit showStatusMessage(tr("You cannot replace a transition."));
        return;
    }
    if (MLT.isSeekableClip() || MLT.savedProducer() || !xml.isEmpty()) {
        Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
        QString xmlToUse = !xml.isEmpty() ? xml
                                          : MLT.XML(MLT.isClip() ? nullptr : MLT.savedProducer());
        MAIN.undoStack()->push(
            new Timeline::ReplaceCommand(m_model, trackIndex, clipIndex, xmlToUse));
    } else if (!MLT.isSeekableClip()) {
        emitNonSeekableWarning();
    }
}

/*!
    \qmlmethod void TimelineDock::createOrEditMarker()
    \brief Creates a new marker at the playhead, or opens the edit dialog if one already exists there.
*/

void TimelineDock::createOrEditMarker()
{
    if (!m_model.trackList().count() || MLT.producer()->get_length() <= 1)
        return;
    int index = m_markersModel.markerIndexForPosition(m_position);
    if (index >= 0) {
        editMarker(index);
        return;
    }
    createMarker();
}

/*!
    \qmlmethod void TimelineDock::createOrEditSelectionMarker()
    \brief Creates a range marker spanning the current clip selection, or edits the existing one.
*/

void TimelineDock::detectInSelectedClip(int mode)
{
    // mode: 0 = scene changes, 1 = silence, 2 = black frames
    const bool silence = mode == 1;
    const bool black = mode == 2;
    if (m_detectProcess) {
        emit showStatusMessage(tr("Detection is already running"));
        return;
    }
    const auto selected = selection();
    if (selected.size() != 1 || !isMultitrackValid()) {
        emit showStatusMessage(tr("Select one clip in the timeline first"));
        return;
    }
    const int trackIndex = selected.first().y();
    const int clipIndex = selected.first().x();
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info || !info->producer || !info->producer->is_valid() || isBlank(trackIndex, clipIndex)
        || isTransition(trackIndex, clipIndex)) {
        emit showStatusMessage(tr("Select one clip in the timeline first"));
        return;
    }
    const double speed = info->producer->get("warp_speed")
                             ? info->producer->get_double("warp_speed")
                             : 1.0;
    QString resource = QString::fromUtf8(info->producer->get("warp_resource"));
    if (resource.isEmpty())
        resource = QString::fromUtf8(info->producer->get("resource"));
    if (resource.isEmpty() || !QFileInfo::exists(resource) || speed != 1.0) {
        emit showStatusMessage(tr("Detection needs a media file clip at normal speed"));
        return;
    }
    const double fps = MLT.profile().fps();
    const int clipStart = info->start;
    const int frameIn = info->frame_in;
    const int length = info->frame_count;

    QStringList args{"-hide_banner", "-nostats", "-ss", QString::number(frameIn / fps, 'f', 3),
                     "-t", QString::number(length / fps, 'f', 3), "-i", resource};
    if (silence)
        args << "-vn" << "-sn" << "-af" << "silencedetect=noise=-35dB:duration=0.5";
    else if (black)
        args << "-an" << "-sn" << "-vf" << "blackdetect=d=0.1:pix_th=0.10";
    else
        args << "-an" << "-sn" << "-vf" << "select='gt(scene,0.35)',showinfo";
    args << "-f" << "null" << "-";

    m_detectProcess = new QProcess(this);
    m_detectProcess->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_detectProcess,
            &QProcess::finished,
            this,
            [=](int exitCode, QProcess::ExitStatus status) {
                const QString log = QString::fromUtf8(m_detectProcess->readAll());
                m_detectProcess->deleteLater();
                m_detectProcess = nullptr;
                if (status != QProcess::NormalExit || exitCode != 0) {
                    LOG_WARNING() << "detection failed" << exitCode << log.right(500);
                    emit showStatusMessage(tr("Detection failed (FFmpeg exit %1)").arg(exitCode));
                    return;
                }
                auto toFrame = [&](double seconds) {
                    return qBound(clipStart, clipStart + qRound(seconds * fps), clipStart + length - 1);
                };
                QList<Markers::Marker> found;
                if (silence || black) {
                    static const QRegularExpression silenceStartRe("silence_start: (-?[0-9.]+)");
                    static const QRegularExpression silenceEndRe("silence_end: (-?[0-9.]+)");
                    static const QRegularExpression blackStartRe("black_start:(-?[0-9.]+)");
                    static const QRegularExpression blackEndRe("black_end:(-?[0-9.]+)");
                    const auto &startRe = black ? blackStartRe : silenceStartRe;
                    const auto &endRe = black ? blackEndRe : silenceEndRe;
                    auto starts = startRe.globalMatch(log);
                    auto ends = endRe.globalMatch(log);
                    while (starts.hasNext()) {
                        Markers::Marker m;
                        m.start = toFrame(qMax(0.0, starts.next().captured(1).toDouble()));
                        m.end = ends.hasNext() ? toFrame(ends.next().captured(1).toDouble())
                                               : clipStart + length - 1;
                        m.text = black ? tr("Black %1").arg(found.size() + 1)
                                       : tr("Silence %1").arg(found.size() + 1);
                        m.color = black ? QColor(0x20, 0x20, 0x20) : QColor(0x80, 0x80, 0x80);
                        if (m.end > m.start)
                            found << m;
                    }
                } else {
                    static const QRegularExpression re("pts_time:([0-9.]+)");
                    auto it = re.globalMatch(log);
                    while (it.hasNext()) {
                        Markers::Marker m;
                        m.start = m.end = toFrame(it.next().captured(1).toDouble());
                        m.text = tr("Scene %1").arg(found.size() + 1);
                        m.color = QColor(0xE5, 0x1A, 0x2E);
                        if (m.start > clipStart)
                            found << m;
                    }
                }
                const int limit = 200;
                if (found.size() > limit)
                    found = found.mid(0, limit);
                if (found.isEmpty()) {
                    emit showStatusMessage(silence ? tr("No silence found in the clip")
                                           : black ? tr("No black frames found in the clip")
                                                   : tr("No scene changes found in the clip"));
                    return;
                }
                MAIN.undoStack()->beginMacro(silence ? tr("Detect silence")
                                             : black ? tr("Detect black frames")
                                                     : tr("Detect scene changes"));
                for (const auto &m : found)
                    m_markersModel.append(m);
                MAIN.undoStack()->endMacro();
                emit showStatusMessage(silence ? tr("Added %n silence marker(s)", nullptr, found.size())
                                       : black ? tr("Added %n black frame marker(s)", nullptr, found.size())
                                               : tr("Added %n scene marker(s)", nullptr, found.size()));
            });
    emit showStatusMessage(silence ? tr("Detecting silence...")
                           : black ? tr("Detecting black frames...")
                                   : tr("Detecting scene changes..."));
    m_detectProcess->start(QFileInfo(qApp->applicationDirPath(), "ffmpeg").absoluteFilePath(), args);
}

Mlt::Producer *TimelineDock::musicUnder(int start, int length, int &from, int skipTrack)
{
    // Prefer a track marked as background music, then any audio track, the
    // one whose clip covers most of the range.
    int bestTrack = -1, bestClip = -1, bestCover = 0, bestScore = -1;
    for (int t = 0; t < m_model.trackList().size(); ++t) {
        if (t == skipTrack || m_model.trackList().at(t).type != AudioTrackType)
            continue;
        const int clip = clipIndexAtPosition(t, start);
        if (clip < 0 || isBlank(t, clip) || isTransition(t, clip))
            continue;
        auto info = m_model.getClipInfo(t, clip);
        if (!info || !info->producer || !info->producer->is_valid())
            continue;
        // It must already play at start, so beat times line up with it.
        if (info->start > start)
            continue;
        const int cover = qMin(start + length, info->start + info->frame_count) - start;
        const int score = (m_model.getTrackRole(t) == BackgroundMusicAudioRole ? 1000000 : 0) + cover;
        if (cover > 0 && score > bestScore) {
            bestScore = score;
            bestTrack = t;
            bestClip = clip;
            bestCover = cover;
        }
    }
    if (bestTrack < 0 || bestCover < qRound(4 * MLT.profile().fps()))
        return nullptr;
    auto info = m_model.getClipInfo(bestTrack, bestClip);
    auto copy = new Mlt::Producer(MLT.profile(),
                                  "xml-string",
                                  MLT.XML(info->producer).toUtf8().constData());
    if (!copy->is_valid()) {
        delete copy;
        return nullptr;
    }
    from = info->frame_in + qMax(0, start - info->start);
    LOG_INFO() << "beat source: audio track" << bestTrack << "clip" << bestClip << "from" << from;
    return copy;
}

void TimelineDock::markBeatsInSelectedClip()
{
    const auto selected = selection();
    if (selected.size() != 1 || !isMultitrackValid() || !MAIN.multitrack()) {
        emit showStatusMessage(tr("Select the music clip in the timeline first"));
        return;
    }
    const int trackIndex = selected.first().y();
    const int clipIndex = selected.first().x();
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info || isBlank(trackIndex, clipIndex) || isTransition(trackIndex, clipIndex)) {
        emit showStatusMessage(tr("Select the music clip in the timeline first"));
        return;
    }
    const double fps = MLT.profile().fps();
    const int start = info->start;
    const int length = info->frame_count;
    if (fps <= 0.0 || length < qRound(4 * fps)) {
        emit showStatusMessage(tr("The clip is too short to find a beat (4 s or more)"));
        return;
    }
    // The music on an audio track under the clip, alone (owner report: game
    // sound louder than the music hid the beat); else what is heard there.
    // The tempo comes from up to the first minute and is kept for the clip.
    const int window = qMin(length, qRound(60 * fps));
    int from = start;
    std::unique_ptr<Mlt::Producer> source(musicUnder(start, window, from));
    if (!source) {
        from = start;
        source.reset(new Mlt::Producer(MLT.profile(),
                                       "xml-string",
                                       MLT.XML(MAIN.multitrack()).toUtf8().constData()));
    }
    if (!source->is_valid())
        return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const auto beat = BeatDetector::analyzeProducer(*source, from, window, fps);
    QApplication::restoreOverrideCursor();
    LOG_INFO() << "mark beats: bpm" << beat.bpm << "first" << beat.firstBeat << "confidence"
               << beat.confidence;
    if (!beat.valid() || beat.confidence < 1.3) {
        emit showStatusMessage(tr("No steady beat found under the selected clip"));
        return;
    }
    const double period = 60.0 / beat.bpm * fps;
    QList<Markers::Marker> found;
    for (int k = 0;; ++k) {
        const int frame = start + qRound(beat.firstBeat * fps + k * period);
        if (frame >= start + length || found.size() >= 500)
            break;
        Markers::Marker m;
        m.start = m.end = frame;
        m.text = tr("Beat %1").arg(k + 1);
        // Every fourth beat brighter: a likely bar start for cuts.
        m.color = k % 4 == 0 ? QColor("#e040fb") : QColor("#7b1fa2");
        found << m;
    }
    if (found.isEmpty()) {
        emit showStatusMessage(tr("No steady beat found under the selected clip"));
        return;
    }
    MAIN.undoStack()->beginMacro(tr("Mark beats"));
    for (const auto &m : std::as_const(found))
        m_markersModel.append(m);
    MAIN.undoStack()->endMacro();
    emit showStatusMessage(tr("%1 BPM: added %n beat marker(s)", nullptr, found.size())
                               .arg(qRound(beat.bpm)));
}

void TimelineDock::splitSelectedClipAtMarkers()
{
    const auto selected = selection();
    if (selected.size() != 1 || !isMultitrackValid()) {
        emit showStatusMessage(tr("Select one clip in the timeline first"));
        return;
    }
    const int trackIndex = selected.first().y();
    const int clipIndex = selected.first().x();
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info || isBlank(trackIndex, clipIndex) || isTransition(trackIndex, clipIndex)) {
        emit showStatusMessage(tr("Select one clip in the timeline first"));
        return;
    }
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    QList<int> positions;
    for (const auto &m : m_markersModel.getMarkers()) {
        if (m.start > info->start && m.start < info->start + info->frame_count
            && !positions.contains(m.start))
            positions << m.start;
    }
    if (positions.isEmpty()) {
        emit showStatusMessage(tr("No markers inside the selected clip (try Mark Beats first)"));
        return;
    }
    // From the end, so the clip being split keeps its index.
    std::sort(positions.begin(), positions.end(), std::greater<int>());
    setSelection();
    MAIN.undoStack()->beginMacro(tr("Split at markers"));
    for (const int position : std::as_const(positions)) {
        std::vector<int> tracks{trackIndex};
        std::vector<int> clips{clipIndex};
        MAIN.undoStack()->push(new Timeline::SplitCommand(m_model, tracks, clips, position));
    }
    MAIN.undoStack()->endMacro();
    emit showStatusMessage(tr("Split the clip into %n parts", nullptr, positions.size() + 1));
}

void TimelineDock::createOrEditSelectionMarker()
{
    auto selected = selection();
    if (!m_model.trackList().count() || MLT.producer()->get_length() <= 1 || selected.isEmpty()) {
        emit showStatusMessage(tr("Select a clip in the timeline to create a marker around it"));
        return;
    }

    // Find the earliest start and the latest end in the selection
    int start = -1;
    int end = -1;
    getSelectionRange(&start, &end);

    if (start > -1) {
        int index = m_markersModel.markerIndexForRange(start, end);
        if (index >= 0) {
            editMarker(index);
            return;
        } else {
            Markers::Marker marker;
            marker.text = QStringLiteral("Marker %1").arg(m_markersModel.uniqueKey() + 1);
            marker.color = Settings.markerColor();
            marker.start = start;
            marker.end = end;
            m_markersModel.append(marker);
            emit showStatusMessage(tr("Added marker: \"%1\".").arg(marker.text));
            return;
        }
    }
}

/*!
    \qmlmethod void TimelineDock::createMarker()
    \brief Creates a new marker at the current playhead position.
*/

void TimelineDock::createMarker()
{
    if (!m_model.trackList().count() || MLT.producer()->get_length() <= 1)
        return;
    int index = m_markersModel.markerIndexForPosition(m_position);
    if (index >= 0) {
        return;
    }
    Markers::Marker marker;
    marker.text = QStringLiteral("Marker %1").arg(m_markersModel.uniqueKey() + 1);
    marker.color = Settings.markerColor();
    marker.start = position();
    marker.end = position();
    m_markersModel.append(marker);
    emit showStatusMessage(tr("Added marker: \"%1\". Hold %2 and drag to create a range")
                               .arg(marker.text, QmlApplication::OS() == "macOS" ? "⌘" : "Ctrl"));
}

/*!
    \qmlmethod void TimelineDock::createColorMarker(string name, color color)
    \brief Adds a marker named \a name with \a color at the playhead, or recolors
    the marker already there.
*/

void TimelineDock::createColorMarker(const QString &name, const QColor &color)
{
    if (!m_model.trackList().count() || MLT.producer()->get_length() <= 1)
        return;
    int index = m_markersModel.markerIndexForPosition(m_position);
    if (index >= 0) {
        Markers::Marker marker = m_markersModel.getMarker(index);
        if (marker.color.name() != color.name()) {
            m_markersModel.setColor(index, color);
        }
        LOG_INFO() << "Marker: recolored" << index << "to" << color.name() << "at" << m_position;
        emit showStatusMessage(tr("Marker \"%1\" is now %2").arg(marker.text, name));
        return;
    }
    int count = 1;
    for (const auto &m : m_markersModel.getMarkers()) {
        if (m.color.name() == color.name())
            ++count;
    }
    Markers::Marker marker;
    marker.text = QStringLiteral("%1 %2").arg(name).arg(count);
    marker.color = color;
    marker.start = position();
    marker.end = position();
    m_markersModel.append(marker);
    LOG_INFO() << "Marker: added" << marker.text << color.name() << "at" << marker.start;
    emit showStatusMessage(tr("Added marker: \"%1\"").arg(marker.text));
}

/*!
    \brief Adds the sound of a combined preset at \a position on the first
    audio track that is free there, or on a new audio track. \a sound is a
    path relative to the bundled elements folder, or an absolute path.
*/

bool TimelineDock::addOverlayAt(const QString &xml, int position, int maxFrames, int *placedTrack)
{
    if (!isMultitrackValid() || xml.isEmpty())
        return false;
    Mlt::Producer producer(MLT.profile(), "xml-string", xml.toUtf8().constData());
    if (!producer.is_valid())
        return false;
    int length = producer.get_playtime();
    if (maxFrames > 0 && length > maxFrames) {
        producer.set_in_and_out(producer.get_in(), producer.get_in() + maxFrames - 1);
        length = maxFrames;
    }
    position = qMax(0, position);
    // Above the track of the selected clip (or the current track): video
    // tracks are listed top first, so "above" is a smaller index.
    int below = currentTrack();
    if (!selection().isEmpty())
        below = selection().first().y();
    int trackIndex = -1;
    for (int i = qMin(below, m_model.trackList().size()) - 1; i >= 0 && trackIndex < 0; --i) {
        if (m_model.trackList().at(i).type != VideoTrackType || isTrackLocked(i))
            continue;
        const int first = clipIndexAtPosition(i, position);
        const int last = clipIndexAtPosition(i, position + length - 1);
        const bool free = first < 0
                          || (isBlank(i, first)
                              && (last == first || (last < 0 && first >= clipCount(i) - 1)));
        if (free)
            trackIndex = i;
    }
    if (trackIndex < 0)
        trackIndex = addVideoTrack();
    LOG_INFO() << "overlay at" << position << "track" << trackIndex << "frames" << length;
    overwrite(trackIndex, position, MLT.XML(&producer), false);
    if (placedTrack)
        *placedTrack = trackIndex;
    return true;
}

void TimelineDock::addComboSound(const QString &sound, int position)
{
    QString path = sound;
    if (QFileInfo(path).isRelative()) {
        auto dir = QmlApplication::dataDir();
        dir.cd("shotcut");
        dir.cd("elements");
        path = dir.filePath(sound);
    }
    if (!QFileInfo::exists(path)) {
        LOG_WARNING() << "combo sound not found" << path;
        return;
    }
    Mlt::Producer producer(MLT.profile(), path.toUtf8().constData());
    if (!producer.is_valid())
        return;
    const int length = producer.get_playtime();
    int trackIndex = -1;
    for (int i = 0; i < m_model.trackList().size() && trackIndex < 0; ++i) {
        if (m_model.trackList().at(i).type != AudioTrackType || isTrackLocked(i))
            continue;
        const int first = clipIndexAtPosition(i, position);
        const int last = clipIndexAtPosition(i, position + length - 1);
        // Free: past the end of the track, or one blank that covers the sound
        // (possibly running past the end of the track).
        const bool free = first < 0
                          || (isBlank(i, first)
                              && (last == first || (last < 0 && first >= clipCount(i) - 1)));
        if (free)
            trackIndex = i;
    }
    if (trackIndex < 0)
        trackIndex = addAudioTrack();
    LOG_INFO() << "combo sound" << QFileInfo(path).fileName() << "track" << trackIndex << "at"
               << position;
    overwrite(trackIndex, position, MLT.XML(&producer), false);
}

/*!
    \qmlmethod void TimelineDock::editMarker(int markerIndex)
    \brief Opens the edit dialog for the marker at \a markerIndex.
*/

void TimelineDock::editMarker(int markerIndex)
{
    Markers::Marker marker = m_markersModel.getMarker(markerIndex);
    EditMarkerDialog dialog(this,
                            marker.text,
                            marker.color,
                            marker.start,
                            marker.end,
                            m_model.tractor()->get_length() - 1);
    dialog.setWindowModality(QmlApplication::dialogModality());
    if (dialog.exec() == QDialog::Accepted) {
        marker.text = dialog.getText();
        marker.color = dialog.getColor();
        marker.start = dialog.getStart();
        marker.end = dialog.getEnd();
        m_markersModel.update(markerIndex, marker);
    }
}

/*!
    \qmlmethod void TimelineDock::deleteMarker(int markerIndex)
    \brief Deletes the marker at \a markerIndex, or the marker at the playhead if \a markerIndex is \c -1.
*/

void TimelineDock::deleteMarker(int markerIndex)
{
    if (markerIndex < 0) {
        markerIndex = m_markersModel.markerIndexForPosition(m_position);
    }
    if (markerIndex >= 0) {
        m_markersModel.remove(markerIndex);
    }
}

/*!
    \qmlmethod void TimelineDock::seekNextMarker()
    \brief Seeks the playhead to the next marker after the current position.
*/

void TimelineDock::seekNextMarker()
{
    int nextPos = m_markersModel.nextMarkerPosition(m_position);
    if (nextPos >= 0) {
        setPosition(nextPos);
        emit markerSeeked(m_markersModel.markerIndexForPosition(nextPos));
    }
}

/*!
    \qmlmethod void TimelineDock::seekPrevMarker()
    \brief Seeks the playhead to the previous marker before the current position.
*/

void TimelineDock::seekPrevMarker()
{
    int prevPos = m_markersModel.prevMarkerPosition(m_position);
    if (prevPos >= 0) {
        setPosition(prevPos);
        emit markerSeeked(m_markersModel.markerIndexForPosition(prevPos));
    }
}

void TimelineDock::onFilterModelChanged()
{
    if (m_updateCommand) {
        m_updateCommand->setPosition(-1, -1, -1);
    }
}

/*!
    \qmlmethod void TimelineDock::trimClipIn(bool ripple)
    \brief Trims the in-point of the clip under the playhead to the current time position.
    If \a ripple is \c true, downstream clips shift accordingly.
*/

void TimelineDock::trimClipIn(bool ripple)
{
    trimClipAtPlayhead(TimelineDock::TrimInPoint, ripple);
}

/*!
    \qmlmethod void TimelineDock::trimClipOut(bool ripple)
    \brief Trims the out-point of the clip under the playhead to the current time position.
    If \a ripple is \c true, downstream clips shift accordingly.
*/

void TimelineDock::trimClipOut(bool ripple)
{
    trimClipAtPlayhead(TimelineDock::TrimOutPoint, ripple);
}

void TimelineDock::initLoad()
{
    load(false);
}

void TimelineDock::handleDrop(int trackIndex, int position, QString xmlOrUrls)
{
    if (xmlOrUrls.startsWith(kFileUrlProtocol)) {
        QList<QUrl> urls;
        auto strings = xmlOrUrls.split(kFilesUrlDelimiter);
        for (auto &s : strings) {
#ifdef Q_OS_WIN
            if (!s.startsWith(kFileUrlProtocol)) {
                s.prepend(kFileUrlProtocol);
            }
#endif
            urls << s;
        }

        // Use QTimer to workaround stupid drag from Windows Explorer bug
        QTimer::singleShot(0, this, [=]() {
            QString xml;
            int i = 0, count = urls.size();

            // Handle drop from file manager to empty project.
            if (!MLT.producer() || !MLT.producer()->is_valid()) {
                QUrl url = urls.first();
                Mlt::Properties properties;
                properties.set(kShotcutSkipConvertProperty, 1);
                if (!MAIN.open(Util::removeFileScheme(url), &properties, false /* play */))
                    MAIN.open(Util::removeFileScheme(url, false), &properties, false /* play */);
            }

            LongUiTask longTask(QObject::tr("Drop Files"));
            Mlt::Playlist playlist(MLT.profile());
            ResourceDialog dialog(this);
            for (const auto &path : Util::sortedFileList(urls)) {
                if (MAIN.isSourceClipMyProject(path, /* withDialog */ false))
                    continue;
                if (MLT.checkFile(path)) {
                    MAIN.showStatusMessage(QObject::tr("Failed to open ").append(path));
                    continue;
                }
                longTask.reportProgress(Util::baseName(path), i++, count);
                Mlt::Producer p;
                if (path.endsWith(".mlt") || path.endsWith(".xml")) {
                    p = Util::openMltVirtualClip(path);
                    if (!p.is_valid()) {
                        MAIN.showStatusMessage(tr("Failed to open ").append(path));
                        continue;
                    }
                } else {
                    p = Mlt::Producer(MLT.profile(), path.toUtf8().constData());
                }
                if (p.is_valid()) {
                    if (!qstrcmp(p.get("mlt_service"), "avformat") && !p.get_int("seekable")) {
                        MAIN.showStatusMessage(QObject::tr("Not adding non-seekable file: ")
                                               + Util::baseName(path));
                        continue;
                    }
                    Mlt::Producer *producer = MLT.setupNewProducer(&p);
                    producer->set(kShotcutSkipConvertProperty, 1);
                    if (MLT.isLiveProducer(producer)) {
                        LongUiTask::cancel();
                        DurationDialog durationDialog(this);
                        durationDialog.setDuration(MLT.profile().fps() * 5);
                        if (durationDialog.exec() == QDialog::Accepted) {
                            producer->set_in_and_out(0, durationDialog.duration() - 1);
                        } else {
                            continue;
                        }
                    } else {
                        ProxyManager::generateIfNotExists(*producer);
                    }
                    playlist.append(*producer);
                    dialog.add(producer);
                    delete producer;
                }
            }
            if (!playlist.count())
                return;
            xml = MLT.XML(&playlist);
            if (Settings.showConvertClipDialog() && dialog.producerCount() > 1
                && dialog.hasTroubleClips()) {
                dialog.selectTroubleClips();
                dialog.setWindowTitle(tr("Dropped Files"));
                longTask.cancel();
                dialog.exec();
            } else if (Settings.showConvertClipDialog() && dialog.producerCount() == 1) {
                Mlt::Producer producer = dialog.producer(0);
                QString convertAdvice = Util::getConversionAdvice(&producer);
                if (!convertAdvice.isEmpty()) {
                    longTask.cancel();
                    Util::offerSingleFileConversion(convertAdvice, &producer, this);
                }
            }
            insertOrOverwriteDrop(trackIndex, position, xml);
        });
    } else {
        insertOrOverwriteDrop(trackIndex, position, xmlOrUrls);
    }
}

int TimelineDock::nearestCut(int trackIndex, int position)
{
    const int count = clipCount(trackIndex);
    // Every cut between two real clips is a candidate; take the nearest one.
    int right = -1;
    int bestDistance = std::numeric_limits<int>::max();
    for (int candidate = 1; candidate < count; ++candidate) {
        if (isBlank(trackIndex, candidate) || isBlank(trackIndex, candidate - 1)
            || isTransition(trackIndex, candidate) || isTransition(trackIndex, candidate - 1))
            continue;
        auto info = m_model.getClipInfo(trackIndex, candidate);
        if (!info)
            continue;
        const int distance = qAbs(info->start - position);
        if (distance < bestDistance) {
            bestDistance = distance;
            right = candidate;
        }
    }
    return right;
}

QList<QPair<QString, QString>> TimelineDock::transitionStyles()
{
    return {
        {"prismrush", tr("Prism Rush")},
        {"arcwhip", tr("Arc Whip")},
        {"focusbloom", tr("Focus Bloom")},
        // Patti'studio: cinematic cuts with shared preview paths.
        {"skyfall", tr("Skyfall")},
        {"eclipse", tr("Eclipse")},
        {"echopunch", tr("Echo Punch")},
        {"filmburn", tr("Film Burn")},
        {"stretch", tr("Stretch")},
        {"dissolve", tr("Dissolve")},
        {"dip", tr("Dip to Black")},
        {"flash", tr("Flash")},
        {"zoomin", tr("Zoom In")},
        {"zoomout", tr("Zoom Out")},
        {"spin", tr("Spin")},
        {"whipleft", tr("Whip Pan Left")},
        {"whipright", tr("Whip Pan Right")},
        {"slideup", tr("Slide Up")},
        {"slidedown", tr("Slide Down")},
        {"flashzoom", tr("Flash Zoom")},
        {"glitchpixel", tr("Pixel Glitch")},
        {"blur", tr("Blur")},
        {"shake", tr("Impact Shake")},
        {"glitch", tr("Glitch")},
        {"impactcut", tr("Impact Cut")},
        {"chromazoom", tr("Chromatic Zoom")},
        {"pixelate", tr("Pixelate")},
        {"strobe", tr("Strobe Cut")},
        {"trailerhit", tr("Trailer Blackout")},
        {"invertflash", tr("Invert Flash")},
        {"lightsweep", tr("Light Sweep")},
        {"lightleak", tr("Warm Leak")},
        {"daggerslash", tr("Dagger Slash")},
        {"shadowfog", tr("Shadow Fog")},
        {"maskreveal", tr("Mask Reveal")},
        {"wipeleft", tr("Wipe")},
        {"wipedown", tr("Wipe Down")},
        {"barndoor", tr("Barn Door")},
        {"iris", tr("Circle")},
        {"clock", tr("Clock")},
        {"diagonal", tr("Diagonal")},
        {"blinds", tr("Blinds")},
        {"checker", tr("Checkerboard")},
        {"diamond", tr("Diamond")},
        {"pixeldissolve", tr("Pixel Dissolve")},
        {"spiral", tr("Spiral")},
        {"zigzag", tr("Zigzag")},
        {"hexagon", tr("Hexagons")},
        {"shatter", tr("Shatter")},
        {"starburst", tr("Starburst")},
        {"ripple", tr("Ripple")},
        {"inkblot", tr("Ink Splash")},
        {"slash", tr("Claw Slash")},
        {"lightning", tr("Lightning Split")},
        {"rays", tr("Sun Rays")},
        {"bricks", tr("Bricks")},
    };
}

bool TimelineDock::isPatternWipe(const QString &style)
{
    static const QStringList styles{"blinds",
                                    "checker",
                                    "diamond",
                                    "pixeldissolve",
                                    "spiral",
                                    "zigzag",
                                    "hexagon",
                                    "shatter",
                                    "starburst",
                                    "ripple",
                                    "inkblot",
                                    "slash",
                                    "lightning",
                                    "rays",
                                    "bricks"};
    return styles.contains(style);
}

double TimelineDock::patternWipe(const QString &style, double x, double y)
{
    auto frac = [](double v) { return v - std::floor(v); };
    auto hash = [&](int i, int j) {
        return frac(std::sin(i * 127.1 + j * 311.7) * 43758.5453);
    };
    const double aspect = 16.0 / 9.0;
    double v = x;
    if (style == "blinds") {
        v = frac(y * 8.0); // eight bands open top to bottom together
    } else if (style == "checker") {
        const int cx = int(x * 8.0), cy = int(y * 4.5);
        v = 0.5 * ((cx + cy) % 2) + 0.5 * frac(x * 8.0);
    } else if (style == "diamond") {
        v = (std::abs(x - 0.5) * aspect + std::abs(y - 0.5)) / (0.5 * aspect + 0.5);
    } else if (style == "pixeldissolve") {
        v = hash(int(x * 32.0), int(y * 18.0));
    } else if (style == "spiral") {
        const double dx = (x - 0.5) * aspect, dy = y - 0.5;
        const double angle = std::atan2(dy, dx) / (2.0 * M_PI) + 0.5;
        const double r = std::sqrt(dx * dx + dy * dy) / std::sqrt(0.25 * aspect * aspect + 0.25);
        v = (frac(angle + 0.25) + 2.0 * r) / 3.0;
    } else if (style == "zigzag") {
        v = (x + 0.12 * std::abs(2.0 * frac(y * 6.0) - 1.0)) / 1.12;
    } else if (style == "hexagon") {
        // Honeycomb: whole cells pop in from the middle outwards.
        const double size = 0.06;
        const double qx = (x - 0.5) * aspect / size, qy = (y - 0.5) / size;
        // Axial hex coordinates of the nearest cell centre (pointy top).
        double q = (std::sqrt(3.0) / 3.0 * qx - qy / 3.0), r = 2.0 / 3.0 * qy;
        double cx = q, cz = r, cy = -q - r;
        double rx = std::round(cx), ry = std::round(cy), rz = std::round(cz);
        const double ex = std::abs(rx - cx), ey = std::abs(ry - cy), ez = std::abs(rz - cz);
        if (ex > ey && ex > ez)
            rx = -ry - rz;
        else if (ey > ez)
            ry = -rx - rz;
        else
            rz = -rx - ry;
        const double hx = size * std::sqrt(3.0) * (rx + rz / 2.0) / aspect;
        const double hy = size * 1.5 * rz;
        const double dist = std::sqrt(hx * hx * aspect * aspect + hy * hy)
                            / std::sqrt(0.25 * aspect * aspect + 0.25);
        v = 0.85 * dist + 0.15 * hash(int(rx), int(rz));
    } else if (style == "shatter") {
        // Glass shards (nearest of jittered points) breaking away at random.
        const double gx = x * 7.0, gy = y * 4.0;
        const int ix = int(std::floor(gx)), iy = int(std::floor(gy));
        double best = 1e9;
        int bi = 0, bj = 0;
        for (int j = iy - 1; j <= iy + 1; ++j)
            for (int i = ix - 1; i <= ix + 1; ++i) {
                const double px = i + hash(i, j), py = j + hash(j + 17, i + 5);
                const double d = (px - gx) * (px - gx) + (py - gy) * (py - gy);
                if (d < best) {
                    best = d;
                    bi = i;
                    bj = j;
                }
            }
        v = 0.25 * x + 0.75 * hash(bi + 41, bj + 13);
    } else if (style == "starburst") {
        // A star with twelve points grows from the middle.
        const double dx = (x - 0.5) * aspect, dy = y - 0.5;
        const double angle = std::atan2(dy, dx);
        const double r = std::sqrt(dx * dx + dy * dy) / std::sqrt(0.25 * aspect * aspect + 0.25);
        const double spike = 0.5 + 0.5 * std::cos(angle * 12.0);
        v = r / (0.55 + 0.45 * spike) * 0.55;
    } else if (style == "ripple") {
        // Rings in the water: a circle from the middle with a wavy edge.
        const double dx = (x - 0.5) * aspect, dy = y - 0.5;
        const double r = std::sqrt(dx * dx + dy * dy) / std::sqrt(0.25 * aspect * aspect + 0.25);
        v = (r + 0.06 * std::sin(r * 40.0)) / 1.06;
    } else if (style == "inkblot") {
        // An ink splash: a blob with a ragged, splattered edge.
        const double dx = (x - 0.5) * aspect, dy = y - 0.5;
        const double angle = std::atan2(dy, dx);
        const double r = std::sqrt(dx * dx + dy * dy) / std::sqrt(0.25 * aspect * aspect + 0.25);
        const double edge = 0.18 * std::sin(angle * 5.0 + 1.3) + 0.11 * std::sin(angle * 11.0 + 0.4)
                            + 0.07 * std::sin(angle * 23.0 + 2.1);
        v = r * (1.0 + edge) / 1.36 + 0.05 * hash(int(x * 160.0), int(y * 90.0));
    } else if (style == "slash") {
        // Three claw marks tear across, then widen to fill the screen.
        const double u = (x * aspect + y) / (aspect + 1.0); // along the slash
        const double w = (x * aspect - y + 1.0) / (aspect + 1.0); // across it
        const double band = std::abs(frac(w * 3.0) - 0.5) * 2.0; // 0 in a claw's middle
        v = 0.6 * band + 0.4 * u;
    } else if (style == "lightning") {
        // A jagged bolt down the middle splits the screen and opens sideways.
        double bolt = 0.0, amp = 0.06, freq = 3.0;
        for (int i = 0; i < 4; ++i) {
            const double t = y * freq + i * 1.7;
            const double tri = std::abs(2.0 * frac(t) - 1.0) * 2.0 - 1.0; // -1..1 zigzag
            bolt += amp * tri;
            amp *= 0.5;
            freq *= 2.3;
        }
        v = std::abs(x - 0.5 - bolt) / 0.62;
    } else if (style == "rays") {
        // Sixteen light rays shoot out from the middle and widen until they meet.
        const double dx = (x - 0.5) * aspect, dy = y - 0.5;
        const double angle = std::atan2(dx, -dy) / (2.0 * M_PI) + 0.5; // 0 at the top
        const double ray = frac(angle * 16.0);
        const double r = std::sqrt(dx * dx + dy * dy) / std::sqrt(0.25 * aspect * aspect + 0.25);
        v = 0.6 * ray + 0.4 * r;
    } else if (style == "bricks") {
        // A brick wall builds up from the bottom, row by row.
        const int rows = 9;
        const int row = int((1.0 - y) * rows);
        const double shiftX = (row % 2) ? 0.5 / 6.0 : 0.0;
        const int col = int((x + shiftX) * 6.0);
        v = (row + hash(col, row) * 2.5) / (rows + 2.5);
    }
    return qBound(0.0, v, 1.0);
}

// Patti'studio: keyframes for one side of a cut effect. Positions are frames
// from the filter's in point; the A side plays in [len - n, len - 1], the B
// side in [0, n].
namespace {

QString zoomRect(double zoom, double dx = 0.0, double dy = 0.0)
{
    const double w = 100.0 * zoom;
    const double x = -(w - 100.0) / 2.0 + dx;
    const double y = -(w - 100.0) / 2.0 + dy;
    // The opacity (last value) is required by qtblend.
    return QStringLiteral("%1% %2% %3% %3% 1")
        .arg(x, 0, 'f', 2)
        .arg(y, 0, 'f', 2)
        .arg(w, 0, 'f', 2);
}

// Two keys: value a at frame f1 (with easing type), value b at frame f2.
QString keys(int f1, const QString &type, const QString &a, int f2, const QString &b)
{
    return QStringLiteral("%1%2=%3;%4=%5").arg(f1).arg(type, a).arg(f2).arg(b);
}

QMap<QString, QString> affine()
{
    return {{"mlt_service", "affine"},
            {kShotcutFilterProperty, "affineSizePosition"},
            {"transition.fill", "1"},
            {"transition.distort", "0"},
            {"transition.valign", "middle"},
            {"transition.halign", "center"},
            {"transition.threads", "0"},
            {"background", "color:#00000000"}};
}

// Patti'studio: zoom / shake without rotation. qtblend passes the frame
// through untouched where the movement is at rest; affine redraws every
// frame of the clip (about 6x slower at 1080p, tests/engine/bench_effects.py).
QMap<QString, QString> motionFilter(const QString &rect)
{
    return {{"mlt_service", "qtblend"},
            {kShotcutFilterProperty, "pattistudioMotionKeys"},
            {"rect", rect}};
}

// Patti'studio: IIR blur strength -> Gaussian blur sigma (px at 1080p) that
// looks the same (fitted with melt, scripts/elements/make_looks.py). gblur
// is ~10x faster than frei0r.IIRblur while active, and IIR blur breaks into
// streaks from about 0.85 (the "blur" cut).
double iirSigma(double amount)
{
    static const double table[][2] = {{0, 0},      {0.05, 0.8}, {0.1, 1.2}, {0.2, 2},
                                      {0.3, 3},    {0.35, 4},   {0.4, 5.5}, {0.45, 7},
                                      {0.5, 9},    {0.55, 11.5}, {0.6, 15}, {0.65, 19},
                                      {0.7, 25},   {0.75, 32},  {0.8, 40},  {0.85, 50}};
    const int n = int(sizeof(table) / sizeof(table[0]));
    for (int i = 1; i < n; ++i) {
        if (amount <= table[i][0]) {
            const double p = qMax(0.0, amount - table[i - 1][0])
                             / (table[i][0] - table[i - 1][0]);
            return table[i - 1][1] + (table[i][1] - table[i - 1][1]) * p;
        }
    }
    return table[n - 1][1];
}

// A Gaussian blur keyed on every frame from f1 to f2; strength(p) is the
// IIR blur strength at p in [0, 1].
QMap<QString, QString> blur(int f1, int f2, const std::function<double(double)> &strength)
{
    QStringList list;
    for (int f = f1; f <= f2; ++f) {
        const double p = f2 > f1 ? double(f - f1) / (f2 - f1) : 1.0;
        list << QStringLiteral("%1=%2").arg(f).arg(iirSigma(strength(p)), 0, 'f', 2);
    }
    // sigmaV too: the Blur: Gaussian panel keeps both in step.
    return {{"mlt_service", "avfilter.gblur"},
            {kShotcutFilterProperty, "blur_gaussian_av"},
            {"av.sigma", list.join(';')},
            {"av.sigmaV", list.join(';')}};
}

QMap<QString, QString> brightness(const QString &level)
{
    return {{"mlt_service", "brightness"}, {kShotcutFilterProperty, "brightness"}, {"level", level}};
}

// Patti'studio: a Mask: Simple Shape (frei0r.alphaspot) on frames f1..f2.
// `shape` 0 = rectangle, 0.3 = ellipse (alphaspot's scale); x, y, w, h are
// keyframe strings or plain values (0..1, w and h are half sizes); tilt 0.5
// = upright; inside / outside are the mask values there. Ends with the
// filters to apply through it and a Mask: Apply, all on the same frames so
// the three share one active range (limitToActiveRange).
QList<QMap<QString, QString>> masked(int f1,
                                     int f2,
                                     const QMap<QString, QString> &shape,
                                     const QList<QMap<QString, QString>> &inner)
{
    QMap<QString, QString> start{{"mlt_service", "mask_start"},
                                 {kShotcutFilterProperty, "maskSimpleShape"},
                                 {"filter", "frei0r.alphaspot"},
                                 {"filter.9", "0"}};
    for (auto it = shape.cbegin(); it != shape.cend(); ++it)
        start.insert(it.key(), it.value());
    QList<QMap<QString, QString>> list{start};
    list << inner;
    list << QMap<QString, QString>{{"mlt_service", "mask_apply"},
                                   {kShotcutFilterProperty, "mask_apply"},
                                   {"transition", "qtblend"},
                                   {"transition.threads", "0"},
                                   {"_pattistudio:activeIn", QString::number(f1)},
                                   {"_pattistudio:activeOut", QString::number(f2)}};
    return list;
}

// Side A eases in (accelerates) to the cut, side B eases out from it.
// Types: g = cubic in, q = exponential out, d = quadratic in, h = cubic out.
QList<QMap<QString, QString>> cutEffects(const QString &style, bool sideA, int len, int n,
                                         double aspect = 16.0 / 9.0)
{
    QList<QMap<QString, QString>> list;
    const int a0 = qMax(0, len - n), a1 = len - 1;
    auto motion = [&](const QString &peakRect, double rotate) {
        // Rotation stays on affine: qtblend turns around another origin.
        auto f = rotate != 0.0 ? affine() : motionFilter(QString());
        const char *rectKey = rotate != 0.0 ? "transition.rect" : "rect";
        // While spinning, the zoom runs ahead of the rotation (linear) so
        // the corners of the frame never show.
        const QString inType = rotate != 0.0 ? QString() : QStringLiteral("g");
        const QString outType = rotate != 0.0 ? QString() : QStringLiteral("q");
        if (sideA)
            f[rectKey] = keys(a0, inType, zoomRect(1.0), a1, peakRect);
        else
            f[rectKey] = keys(0, outType, peakRect, n, zoomRect(1.0));
        if (rotate != 0.0)
            f["transition.fix_rotate_x"] = sideA ? keys(a0, "g", "0", a1, QString::number(rotate))
                                                 : keys(0, "q", QString::number(-rotate), n, "0");
        list << f;
    };
    auto blurOf = [&](double amount) {
        // Side A: quadratic in to the cut; side B: cubic out from it.
        if (sideA)
            list << blur(a0, a1, [=](double p) { return amount * p * p; });
        else
            list << blur(0, n, [=](double p) { return amount * (1 - p) * (1 - p) * (1 - p); });
    };
    auto level = [&](double peak) {
        const QString v = QString::number(peak);
        list << brightness(sideA ? keys(a0, "d", "1", a1, v) : keys(0, "h", v, n, "1"));
    };
    // Patti'studio: sample the same path as the hover preview. Restrict all
    // components to this cut so a long clip pays no ongoing processing cost.
    if (CinematicMotion::supports(style)) {
        const int from = sideA ? a0 : 0, to = sideA ? a1 : n;
        QStringList rect, horizontal, vertical, light, split;
        for (int frame = from; frame <= to; ++frame) {
            const double u = double(sideA ? frame - from : to - frame) / qMax(1, to - from);
            const auto pose = CinematicMotion::pose(style, sideA, u);
            const auto key = QString::number(frame) + '=';
            rect << key + zoomRect(pose.zoom, pose.x, pose.y);
            horizontal << key + QString::number(pose.sigma, 'f', 3);
            vertical << key + QString::number(pose.sigma * CinematicMotion::verticalRatio(style), 'f', 3);
            light << key + QString::number(pose.light, 'f', 4);
            if (CinematicMotion::hasSplit(style))
                split << key + QString::number(0.5 + pose.split, 'f', 5);
        }
        list << motionFilter(rect.join(';'));
        list << QMap<QString, QString>{{"mlt_service", "avfilter.gblur"},
                                       {kShotcutFilterProperty, "blur_gaussian_av"},
                                       {"av.sigma", horizontal.join(';')},
                                       {"av.sigmaV", vertical.join(';')}};
        if (!split.isEmpty())
            list << QMap<QString, QString>{{"mlt_service", "frei0r.rgbsplit0r"},
                                           {kShotcutFilterProperty, "frei0r.rgbsplit0r"},
                                           {"0", "0.5"}, {"1", split.join(';')}};
        list << brightness(light.join(';'));
    } else if (style == "filmburn" || style == "stretch") {
        // Patti'studio: both keyed on every frame, peak on the cut.
        // Film Burn: the picture overexposes into warm orange light with a
        // soft bloom, like the end of a film reel, and B develops out of it.
        // Stretch: the picture stretches sideways into the cut with a
        // horizontal smear and B snaps back from the stretch (a squash and
        // stretch whip; qtblend and a Gaussian blur only, no masks).
        const int from = sideA ? a0 : 0, to = sideA ? a1 : n;
        QMap<QString, QStringList> k;
        for (int frame = from; frame <= to; ++frame) {
            const double p = double(frame - from) / qMax(1, to - from);
            const double e = sideA ? p * p : (1 - p) * (1 - p) * (1 - p);
            const QString key = QString::number(frame) + '=';
            auto add = [&](const char *name, double value, int digits = 3) {
                k[name] << key + QString::number(value, 'f', digits);
            };
            if (style == "filmburn") {
                add("av.rh", 0.5 * e);
                add("av.gh", 0.02 * e);
                add("av.bh", -0.45 * e);
                add("av.rm", 0.35 * e);
                add("av.gm", -0.05 * e);
                add("av.bm", -0.35 * e);
                add("av.rs", 0.12 * e);
                add("av.bs", -0.2 * e);
                add("av.brightness", 0.42 * e * e);
                add("av.saturation", 1 + 0.35 * e);
                add("av.sigma", 18 * e * e, 2);
            } else {
                const double sx = 1 + (sideA ? 1.6 : 1.3) * e, sy = 1 + 0.08 * e;
                k["rect"] << key
                                 + QStringLiteral("%1% %2% %3% %4% 1")
                                       .arg(-(100 * sx - 100) / 2, 0, 'f', 2)
                                       .arg(-(100 * sy - 100) / 2, 0, 'f', 2)
                                       .arg(100 * sx, 0, 'f', 2)
                                       .arg(100 * sy, 0, 'f', 2);
                add("av.sigma", 28 * e * e, 2);
            }
        }
        if (style == "filmburn") {
            QMap<QString, QString> balance{{"mlt_service", "avfilter.colorbalance"}};
            for (const char *name : {"av.rh", "av.gh", "av.bh", "av.rm", "av.gm", "av.bm", "av.rs", "av.bs"})
                balance[name] = k[name].join(';');
            list << balance;
            list << QMap<QString, QString>{{"mlt_service", "avfilter.eq"},
                                           {"av.brightness", k["av.brightness"].join(';')},
                                           {"av.saturation", k["av.saturation"].join(';')}};
            list << QMap<QString, QString>{{"mlt_service", "avfilter.gblur"},
                                           {kShotcutFilterProperty, "blur_gaussian_av"},
                                           {"av.sigma", k["av.sigma"].join(';')},
                                           {"av.sigmaV", k["av.sigma"].join(';')}};
        } else {
            list << motionFilter(k["rect"].join(';'));
            QStringList none;
            for (int frame = from; frame <= to; ++frame)
                none << QString::number(frame) + "=0";
            list << QMap<QString, QString>{{"mlt_service", "avfilter.gblur"},
                                           {kShotcutFilterProperty, "blur_gaussian_av"},
                                           {"av.sigma", k["av.sigma"].join(';')},
                                           {"av.sigmaV", none.join(';')}};
        }
    } else if (style == "zoomin") {
        motion(zoomRect(sideA ? 1.8 : 1.6), 0.0);
        blurOf(0.55);
    } else if (style == "zoomout") {
        // Pull back: A blurs into the cut, B settles from a close-up.
        if (!sideA)
            motion(zoomRect(2.0), 0.0);
        blurOf(0.5);
    } else if (style == "spin") {
        // Patti'studio: qtblend turns the picture round the rect's top-left
        // corner, so each frame's rect is placed to turn it round the middle
        // of the frame, zoomed at least enough to cover the frame at that
        // angle (no corners ever show, also in vertical projects). Keyed on
        // every frame: about 2.8x faster than affine while it runs.
        const int from = sideA ? a0 : 0, to = sideA ? a1 : n;
        const double wide = qMax(aspect, 1.0 / qMax(aspect, 0.01));
        QStringList rect, rotation;
        for (int frame = from; frame <= to; ++frame) {
            const double p = double(frame - from) / qMax(1, to - from);
            // A speeds up into the cut, B slows down after it.
            const double e = sideA ? p * p * p : (1 - p) * (1 - p) * (1 - p);
            const double angle = (sideA ? 90.0 : -90.0) * e;
            const double t = qDegreesToRadians(angle);
            const double cover = qAbs(qCos(t)) + wide * qAbs(qSin(t));
            const double zoom = qMax(1.0 + 1.6 * e, e > 0 ? cover * 1.01 : 1.0);
            const double x = 50.0 - zoom * (50.0 * qCos(t) - 50.0 * qSin(t) / aspect);
            const double y = 50.0 - zoom * (50.0 * qSin(t) * aspect + 50.0 * qCos(t));
            const QString key = QString::number(frame) + '=';
            rect << key
                        + QStringLiteral("%1% %2% %3% %3% 1")
                              .arg(x, 0, 'f', 3)
                              .arg(y, 0, 'f', 3)
                              .arg(100.0 * zoom, 0, 'f', 3);
            rotation << key + QString::number(angle, 'f', 3);
        }
        auto f = motionFilter(rect.join(';'));
        f["rotation"] = rotation.join(';');
        list << f;
        blurOf(0.6);
    } else if (style == "whipleft" || style == "whipright" || style == "slideup"
               || style == "slidedown") {
        // Zoomed in so the edges never show while the frame moves.
        const double sign = style == "whipright" ? 1.0 : -1.0;
        const double shift = 30.0 * (sideA ? sign : -sign);
        const double vertical = 30.0 * (sideA ? -1.0 : 1.0) * (style == "slidedown" ? -1.0 : 1.0);
        motion(style.startsWith("slide") ? zoomRect(1.6, 0.0, vertical) : zoomRect(1.6, shift, 0.0), 0.0);
        // Stretch the blur along the pan rather than losing detail on both axes.
        blurOf(0.65);
        const auto crossAxis = blur(sideA ? a0 : 0, sideA ? a1 : n, [sideA](double p) {
            const double u = sideA ? p : 1 - p;
            return 0.25 * u * u;
        });
        const QString axis = style.startsWith("slide") ? "av.sigma" : "av.sigmaV";
        list.last()[axis] = crossAxis.value(axis);
    } else if (style == "flashzoom") {
        // Punch in to a white flash on the cut, B settles from close up.
        motion(zoomRect(sideA ? 1.45 : 1.35), 0.0);
        blurOf(0.4);
        level(2.25);
    } else if (style == "glitchpixel") {
        // Blocks and an RGB split grow into the cut and fade after it.
        const QString v = sideA ? keys(a0, "d", "0", a1, "0.05") : keys(0, "h", "0.05", n, "0");
        list << QMap<QString, QString>{{"mlt_service", "frei0r.pixeliz0r"},
                                       {kShotcutFilterProperty, "frei0r.pixeliz0r"},
                                       {"0", v},
                                       {"1", v}};
        list << QMap<QString, QString>{{"mlt_service", "frei0r.rgbsplit0r"},
                                       {kShotcutFilterProperty, "frei0r.rgbsplit0r"},
                                       {"0", "0.5"},
                                       {"1", sideA ? keys(a0, "d", "0.5", a1, "0.6")
                                                   : keys(0, "h", "0.6", n, "0.5")}};
    } else if (style == "blur") {
        blurOf(0.85);
    } else if (style == "flash") {
        level(3.5);
    } else if (style == "dip") {
        level(0.0);
    } else if (style == "glitch") {
        // RGB split and jumps in steps, strongest at the cut. The 12% zoom
        // covers the jumps plus the split's edge strips (6% margin a side).
        QStringList split, rect;
        const int from = sideA ? a0 : 0, to = sideA ? a1 : n;
        for (int f = from; f <= to; f += 2) {
            const double t = sideA ? double(f - from) / qMax(1, to - from)
                                   : 1.0 - double(f - from) / qMax(1, to - from);
            const double j = qSin(f * 12.9898 + 78.233) * 43758.5453;
            const double r = 2 * (j - qFloor(j)) - 1;
            const bool on = (f / 2) % 3 != 1 || t > 0.7;
            split << QStringLiteral("%1|=%2").arg(f).arg(on ? 0.5 + 0.18 * t * r : 0.5, 0, 'f', 3);
            rect << QStringLiteral("%1|=%2").arg(f).arg(
                zoomRect(1.12, on ? 2.8 * t * r : 0.0, on ? 1.5 * t * -r : 0.0));
        }
        split << QStringLiteral("%1=0.5").arg(sideA ? a1 + 1 : n + 1);
        rect << QStringLiteral("%1=%2").arg(sideA ? a1 + 1 : n + 1).arg(zoomRect(sideA ? 1.12 : 1.0));
        if (sideA) {
            split.prepend(QStringLiteral("%1|=0.5").arg(qMax(0, a0 - 1)));
            rect.prepend(QStringLiteral("%1|=%2").arg(qMax(0, a0 - 1)).arg(zoomRect(1.0)));
        }
        list << QMap<QString, QString>{{"mlt_service", "frei0r.rgbsplit0r"},
                                       {kShotcutFilterProperty, "frei0r.rgbsplit0r"},
                                       {"0", "0.5"},
                                       {"1", split.join(';')}};
        auto f = motionFilter(QString());
        f["rect"] = rect.join(';');
        list << f;
    } else if (style == "chromazoom") {
        // Zoom punch with an RGB split that peaks on the cut.
        motion(zoomRect(sideA ? 1.5 : 1.4), 0.0);
        list << QMap<QString, QString>{{"mlt_service", "frei0r.rgbsplit0r"},
                                       {kShotcutFilterProperty, "frei0r.rgbsplit0r"},
                                       {"0", "0.5"},
                                       {"1", sideA ? keys(a0, "d", "0.5", a1, "0.62")
                                                   : keys(0, "h", "0.62", n, "0.5")}};
    } else if (style == "pixelate") {
        // Blocks grow into the cut and shrink after it (game-style).
        // 0 is the untouched picture (0.002 left 2-4 px blocks on the whole clip).
        const QString v = sideA ? keys(a0, "d", "0", a1, "0.09")
                                : keys(0, "h", "0.09", n, "0");
        list << QMap<QString, QString>{{"mlt_service", "frei0r.pixeliz0r"},
                                       {kShotcutFilterProperty, "frei0r.pixeliz0r"},
                                       {"0", v},
                                       {"1", v}};
    } else if (style == "strobe") {
        // Hard white / black frames around the cut, like a montage hit.
        QStringList k;
        const int from = sideA ? qMax(a0, a1 - 3) : 0, to = sideA ? a1 : qMin(n, 4);
        if (sideA && from > 0)
            k << QStringLiteral("%1|=1").arg(from - 1);
        for (int f = from; f <= to; f++) {
            const bool white = ((f - from) % 2 == 0) == sideA;
            k << QStringLiteral("%1|=%2").arg(f).arg(white ? "2.6" : "0.25");
        }
        k << QStringLiteral("%1|=1").arg(to + 1);
        list << brightness(k.join(';'));
    } else if (style == "impactcut") {
        // A punches in; B lands with a flash, a shake and an RGB split.
        if (sideA) {
            auto f = motionFilter(QString());
            f["rect"] = keys(qMax(a0, a1 - 3), "g", zoomRect(1.0), a1, zoomRect(1.25));
            list << f;
        } else {
            QStringList shake;
            const int frames = qMax(4, n * 2);
            for (int f = 0; f <= frames; f += 2) {
                const double amp = 7.0 * (1.0 - double(f) / frames);
                const double jx = qSin(f * 12.9898 + 78.233) * 43758.5453;
                const double jy = qSin(f * 12.9898 + 2 * 78.233) * 43758.5453;
                shake << QStringLiteral("%1=%2").arg(f).arg(
                    zoomRect(1.14, amp * (2 * (jx - qFloor(jx)) - 1), amp * (2 * (jy - qFloor(jy)) - 1)));
            }
            // Settle back to the untouched picture instead of staying
            // zoomed in for the rest of the clip.
            shake << QStringLiteral("%1h=%2").arg(frames + 2).arg(zoomRect(1.14));
            shake << QStringLiteral("%1=%2").arg(frames + 2 + qMax(6, n)).arg(zoomRect(1.0));
            auto f = motionFilter(QString());
            f["rect"] = shake.join(';');
            list << f;
            list << brightness(keys(0, "h", "2.8", qMax(2, n / 2), "1"));
            list << QMap<QString, QString>{{"mlt_service", "frei0r.rgbsplit0r"},
                                           {kShotcutFilterProperty, "frei0r.rgbsplit0r"},
                                           {"0", "0.5"},
                                           {"1", keys(0, "h", "0.66", n, "0.5")}};
        }
    } else if (style == "trailerhit") {
        // Patti'studio: the trailer beat drop. A falls to black into the cut,
        // B slams in with a white flash and a punch-in that settles.
        if (sideA) {
            level(0.0);
        } else {
            motion(zoomRect(1.3), 0.0);
            list << brightness(keys(0, "h", "2.6", qMax(2, n / 2), "1"));
        }
    } else if (style == "invertflash") {
        // Patti'studio: two black-and-white negative frames on each side of
        // the cut (eq contrast -1, saturation 0), B lands with a punch-in.
        const int from = sideA ? qMax(0, a1 - 1) : 0, to = sideA ? a1 : qMin(1, n);
        QStringList contrast, saturation;
        if (from > 0) {
            contrast << QStringLiteral("%1|=1").arg(from - 1);
            saturation << QStringLiteral("%1|=1").arg(from - 1);
        }
        contrast << QStringLiteral("%1|=-1").arg(from) << QStringLiteral("%1|=1").arg(to + 1);
        saturation << QStringLiteral("%1|=0").arg(from) << QStringLiteral("%1|=1").arg(to + 1);
        list << QMap<QString, QString>{{"mlt_service", "avfilter.eq"},
                                       {"av.contrast", contrast.join(';')},
                                       {"av.saturation", saturation.join(';')}};
        if (!sideA)
            motion(zoomRect(1.2), 0.0);
    } else if (style == "lightsweep") {
        // Patti'studio: a slanted band of light crosses the picture: from
        // the left edge to the middle on A, from the middle off the right
        // edge on B, brightening what it passes (Empatti brief: Light Sweep).
        // The band widens and brightens into a white-out on the cut, so the
        // switch from A to B happens under the light (a narrow band showed A
        // again behind it, then jumped to B).
        const int f1 = sideA ? a0 : 0, f2 = sideA ? a1 : n;
        const QString x = sideA ? keys(a0, "", "-0.2", a1, "0.5") : keys(0, "", "0.5", n, "1.2");
        const QString width = sideA ? keys(a0, "g", "0.08", a1, "0.9") : keys(0, "q", "0.9", n, "0.08");
        const QString light = sideA ? keys(a0, "g", "0.25", a1, "1") : keys(0, "q", "1", n, "0.25");
        // Patti'studio: one pass over the YUV picture in libmltpattistudio
        // (app/mltmodule/filter_sweep.cpp) instead of eq through a Mask:
        // Simple Shape, which converted to RGBA and composited a mask layer
        // (about 2x the cost while it runs). Same band: 20 degrees, soft
        // edges, light added and colour washed out to 40%.
        list << QMap<QString, QString>{{"mlt_service", "pattistudio_sweep"},
                                       {"x", x},
                                       {"width", width},
                                       {"light", light},
                                       {"saturation", "0.4"},
                                       {"angle", "20"},
                                       {"softness", "0.35"}};
    } else if (style == "lightleak") {
        // Patti'studio: Warm Leak (light leak, 2026 edit trend): a wide, very soft
        // band of warm amber light drifts in from the left, swells over the
        // cut so A and B swap under it, and drifts off to the right; a
        // fainter rose band trails it at another angle. Two passes of the
        // Light Sweep filter (YUV, no masks), keyed on every frame.
        const int from = sideA ? a0 : 0, to = sideA ? a1 : n;
        QMap<QString, QStringList> k;
        for (int frame = from; frame <= to; ++frame) {
            const double p = double(frame - from) / qMax(1, to - from);
            // 0 far from the cut, 1 on it.
            const double e = sideA ? p * p * (3 - 2 * p) : (1 - p) * (1 - p) * (1 + 2 * p);
            // Where the light is: from off the left edge to the middle on
            // A, from the middle off the right edge on B.
            const double travel = sideA ? p : 1 + p;
            const QString key = QString::number(frame) + '=';
            auto add = [&](const char *name, double value) {
                k[name] << key + QString::number(value, 'f', 3);
            };
            add("x", -0.45 + 0.95 * travel);
            add("width", 0.3 + 0.7 * e);
            add("light", 0.06 + 0.5 * e * e);
            add("tint", 0.45 + 0.5 * e);
            add("x2", -0.65 + 0.95 * travel);
            add("width2", 0.18 + 0.5 * e);
            add("light2", 0.04 + 0.22 * e * e);
        }
        list << QMap<QString, QString>{{"mlt_service", "pattistudio_sweep"},
                                       {"x", k["x"].join(';')},
                                       {"width", k["width"].join(';')},
                                       {"light", k["light"].join(';')},
                                       {"saturation", "1"},
                                       {"tint", k["tint"].join(';')},
                                       {"tint_color", "#ffffa040"},
                                       {"angle", "-24"},
                                       {"softness", "1"}};
        list << QMap<QString, QString>{{"mlt_service", "pattistudio_sweep"},
                                       {"x", k["x2"].join(';')},
                                       {"width", k["width2"].join(';')},
                                       {"light", k["light2"].join(';')},
                                       {"saturation", "1"},
                                       {"tint", "0.5"},
                                       {"tint_color", "#ffff5a8c"},
                                       {"angle", "-38"},
                                       {"softness", "1"}};
    } else if (style == "daggerslash") {
        // Patti'studio: Dagger Slash (Seeker brief). On A a violet blade
        // stroke cuts across, then a crimson one crosses it, and the four
        // pieces start to slide apart along the cuts; B opens with the same
        // two strokes, its pieces sliding back together as the light fades.
        // One Blade Slash pass (pattistudio_slash), keyed on every frame.
        const int from = sideA ? a0 : 0, to = sideA ? a1 : n;
        QMap<QString, QStringList> k;
        auto ramp = [](double x) {
            x = qBound(0.0, x, 1.0);
            return x * x * (3 - 2 * x);
        };
        for (int frame = from; frame <= to; ++frame) {
            const double p = double(frame - from) / qMax(1, to - from);
            const QString key = QString::number(frame) + '=';
            auto add = [&](const char *name, double value) {
                k[name] << key + QString::number(value, 'f', 4);
            };
            if (sideA) {
                add("draw1", ramp(p / 0.4));
                add("draw2", ramp((p - 0.3) / 0.4));
                add("split", 0.035 * ramp((p - 0.7) / 0.3));
                add("glow", 1.0);
            } else {
                const double e = (1 - p) * (1 - p) * (1 - p);
                add("draw1", 1.0);
                add("draw2", 1.0);
                add("split", 0.035 * ramp((0.6 - p) / 0.6));
                add("glow", e);
            }
        }
        list << QMap<QString, QString>{{"mlt_service", "pattistudio_slash"},
                                       {"draw1", k["draw1"].join(';')},
                                       {"draw2", k["draw2"].join(';')},
                                       {"split", k["split"].join(';')},
                                       {"glow", k["glow"].join(';')},
                                       {"angle1", "33"},
                                       {"angle2", "-33"},
                                       {"thickness", "0.007"},
                                       {"color1", "#ffa855f7"},
                                       {"color2", "#ffd81838"}};
    } else if (style == "shadowfog") {
        // Patti'studio: Shadow Fog, the stealth cut (Seeker brief). Violet
        // smoke closes in from the edges while the picture pushes in a
        // little; the cut is under the thickest fog, and it clears on B.
        if (sideA) {
            auto f = motionFilter(QString());
            f["rect"] = keys(a0, "d", zoomRect(1.0), a1, zoomRect(1.06));
            list << f;
            list << QMap<QString, QString>{{"mlt_service", "pattistudio_fog"},
                                           {"amount", keys(a0, "d", "0", a1, "1")},
                                           {"density", "0.96"},
                                           {"softness", "0.6"},
                                           {"color", "#ff481078"}};
        } else {
            auto f = motionFilter(QString());
            f["rect"] = keys(0, "h", zoomRect(1.06), n, zoomRect(1.0));
            list << f;
            list << QMap<QString, QString>{{"mlt_service", "pattistudio_fog"},
                                           {"amount", keys(0, "h", "1", n, "0")},
                                           {"density", "0.96"},
                                           {"softness", "0.6"},
                                           {"color", "#ff481078"}};
        }
    } else if (style == "maskreveal") {
        // Patti'studio: B opens from a small rounded window in the middle
        // that grows past the frame; outside it is black (A dips to black).
        if (sideA) {
            level(0.0);
        } else {
            const QString size = keys(0, "h", "0.02", n, "0.9");
            list << masked(0, n,
                           {{"filter.0", "0.3"},
                            {"filter.1", "0.5"},
                            {"filter.2", "0.5"},
                            {"filter.3", size},
                            {"filter.4", size},
                            {"filter.5", "0.5"},
                            {"filter.6", "0.15"},
                            {"filter.7", "1"},
                            {"filter.8", "0"}},
                           {brightness(keys(0, "", "0", n, "0"))});
        }
    } else if (style == "shake") {
        if (sideA) {
            auto f = motionFilter(QString());
            f["rect"] = keys(a0, "g", zoomRect(1.0), a1, zoomRect(1.15));
            list << f;
        } else {
            QStringList shake;
            const int frames = qMax(4, n * 2);
            for (int f = 0; f <= frames; f += 2) {
                const double fall = 1.0 - double(f) / frames;
                const double amp = 6.0 * fall;
                const double jx = qSin(f * 12.9898 + 78.233) * 43758.5453;
                const double jy = qSin(f * 12.9898 + 2 * 78.233) * 43758.5453;
                shake << QStringLiteral("%1=%2").arg(f).arg(
                    zoomRect(1.12, amp * (2 * (jx - qFloor(jx)) - 1), amp * (2 * (jy - qFloor(jy)) - 1)));
            }
            // Settle back to the untouched picture instead of staying
            // zoomed in for the rest of the clip.
            shake << QStringLiteral("%1h=%2").arg(frames + 2).arg(zoomRect(1.12));
            shake << QStringLiteral("%1=%2").arg(frames + 2 + qMax(6, n)).arg(zoomRect(1.0));
            auto f = motionFilter(QString());
            f["rect"] = shake.join(';');
            list << f;
            list << brightness(keys(0, "h", "2.2", n, "1"));
        }
    }
    // Patti'studio: an RGB split leaves 1-3% wide one-colour strips at the
    // sides of the frame (rgbsplit0r has nothing to shift in there). Split
    // before the zoom / shake so the punch-in pushes those strips out of
    // the picture instead of drawing them over it.
    int motionAt = -1;
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].value("mlt_service") == "qtblend" && motionAt < 0)
            motionAt = i;
        if (motionAt >= 0 && i > motionAt && list[i].value("mlt_service") == "frei0r.rgbsplit0r")
            list.move(i, motionAt++);
    }
    return list;
}

// Patti'studio: a cut effect only changes the picture between its first and
// last key (both ends are the untouched picture, or the clip's end). Limit
// the filter to that range so MLT skips it on every other frame of the clip:
// frei0r and avfilter effects cost their full price even when idle (a blur
// at amount 0 still runs at a third of the unfiltered speed).
// The keys are moved to count from the new in point.
void limitToActiveRange(QMap<QString, QString> &filter, double fps)
{
    int first = std::numeric_limits<int>::max(), last = -1;
    for (auto it = filter.cbegin(); it != filter.cend(); ++it) {
        if (it.key() == "mlt_service" || it.key().startsWith("shotcut:"))
            continue;
        int a, b;
        if (Util::keyframeRange(it.value(), fps, &a, &b)) {
            first = qMin(first, a);
            last = qMax(last, b);
        }
    }
    if (last < 0)
        return;
    for (auto it = filter.begin(); it != filter.end(); ++it) {
        if (it.key() == "mlt_service" || it.key().startsWith("shotcut:"))
            continue;
        if (first > 0) {
            const QString shifted = Util::shiftKeyframes(it.value(), -first, fps);
            if (!shifted.isEmpty())
                it.value() = shifted;
        }
    }
    filter.insert(QStringLiteral("_pattistudio:activeIn"), QString::number(first));
    filter.insert(QStringLiteral("_pattistudio:activeOut"), QString::number(last));
}

// Patti'studio: the wipe pattern of Mask Reveal: a rounded box that opens
// from the middle of the frame (a superellipse, darkest in the middle, so
// the luma transition shows B there first). Written once as a 16-bit PGM.
QString maskRevealLuma()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                        + QStringLiteral("/lumas");
    const QString path = dir + QStringLiteral("/rounded-box-v1.pgm");
    if (QFileInfo::exists(path))
        return path;
    QDir().mkpath(dir);
    const int w = 1280, h = 720;
    const double p = 4.0, corner = std::pow(2.0, 1.0 / p);
    QByteArray data = QStringLiteral("P5\n%1 %2\n65535\n").arg(w).arg(h).toLatin1();
    const int header = data.size();
    data.resize(header + w * h * 2);
    auto *out = reinterpret_cast<uchar *>(data.data() + header);
    for (int y = 0; y < h; ++y) {
        const double ny = std::abs((y + 0.5) / h * 2.0 - 1.0);
        for (int x = 0; x < w; ++x) {
            const double nx = std::abs((x + 0.5) / w * 2.0 - 1.0);
            const double d = std::pow(std::pow(nx, p) + std::pow(ny, p), 1.0 / p) / corner;
            const int v = qBound(0, int(d * 65535.0), 65535);
            *out++ = uchar(v >> 8);
            *out++ = uchar(v & 0xff);
        }
    }
    QFile file(path + QStringLiteral(".part"));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size())
        return QString();
    file.close();
    QFile::remove(path);
    if (!file.rename(path))
        return QString();
    return path;
}

// Patti'studio: the wipe pattern of a pattern style (TimelineDock::
// patternWipe), written once as a 16-bit PGM for MLT's luma transition.
QString patternLuma(const QString &style)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                        + QStringLiteral("/lumas");
    const QString path = dir + QStringLiteral("/%1-v1.pgm").arg(style);
    if (QFileInfo::exists(path))
        return path;
    QDir().mkpath(dir);
    const int w = 1280, h = 720;
    QByteArray data = QStringLiteral("P5\n%1 %2\n65535\n").arg(w).arg(h).toLatin1();
    const int header = data.size();
    data.resize(header + w * h * 2);
    auto *out = reinterpret_cast<uchar *>(data.data() + header);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const double d = TimelineDock::patternWipe(style, (x + 0.5) / w, (y + 0.5) / h);
            const int v = qBound(0, int(d * 65535.0), 65535);
            *out++ = uchar(v >> 8);
            *out++ = uchar(v & 0xff);
        }
    }
    QFile file(path + QStringLiteral(".part"));
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size())
        return QString();
    file.close();
    QFile::remove(path);
    if (!file.rename(path))
        return QString();
    return path;
}

} // namespace

bool TimelineDock::applyTransitionStyle(const QString &style, int trackIndex, int position)
{
    static const QHash<QString, int> lumas{{"wipeleft", 1},
                                           {"wipedown", 2},
                                           {"barndoor", 3},
                                           {"diagonal", 7},
                                           {"iris", 16},
                                           {"clock", 22}};
    QString name = style;
    for (const auto &pair : transitionStyles())
        if (pair.first == style)
            name = pair.second;
    LOG_INFO() << "transition style" << style;
    // Mask Reveal overlaps the clips like Dissolve: B opens over A in a
    // rounded box from the middle (as a cut effect it went through black).
    const QString lumaFile = style == "maskreveal" ? maskRevealLuma()
                             : isPatternWipe(style) ? patternLuma(style)
                                                    : QString();
    if (style == "dissolve" || lumas.contains(style) || !lumaFile.isEmpty()) {
        if (trackIndex < 0)
            trackIndex = currentTrack();
        if (!applyDefaultTransition(trackIndex, position))
            return false;
        if (lumas.contains(style) || !lumaFile.isEmpty()) {
            const auto sel = selection();
            if (sel.size() == 1 && isTransition(sel.first().y(), sel.first().x())) {
                auto info = m_model.getClipInfo(sel.first().y(), sel.first().x());
                if (info && info->producer) {
                    Mlt::Tractor tractor(*info->producer);
                    QScopedPointer<Mlt::Service> service(tractor.producer());
                    while (service && service->is_valid()) {
                        if (service->type() == mlt_service_transition_type) {
                            Mlt::Transition transition(*service);
                            const QString kind = transition.get("mlt_service");
                            if (kind == "luma" || kind == "movit.luma_mix") {
                                transition.set("resource",
                                               !lumaFile.isEmpty()
                                                   ? lumaFile.toUtf8().constData()
                                                   : QStringLiteral("%luma%1.pgm")
                                                         .arg(lumas.value(style), 2, 10, QChar('0'))
                                                         .toLatin1()
                                                         .constData());
                                // Blocky patterns keep crisp edges.
                                const bool blocky = style == "blinds" || style == "checker"
                                                    || style == "pixeldissolve" || style == "hexagon"
                                                    || style == "shatter" || style == "bricks";
                                transition.set("softness", blocky ? 0.02 : !lumaFile.isEmpty() ? 0.05 : 0.1);
                                transition.set("progressive", 1);
                            }
                        }
                        service.reset(service->producer());
                    }
                    emitSelectedFromSelection();
                    MLT.refreshConsumer();
                }
            }
        }
        emit showStatusMessage(tr("%1 added at the cut").arg(name));
        return true;
    }
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (position < 0)
        position = m_position;
    if (trackIndex < 0 || trackIndex >= m_model.trackList().size() || isTrackLocked(trackIndex)) {
        emit showStatusMessage(tr("Select an unlocked track first"));
        return false;
    }
    const int right = nearestCut(trackIndex, position);
    if (right < 0) {
        emit showStatusMessage(tr("Move the playhead near a cut between two clips"));
        return false;
    }
    auto leftInfo = m_model.getClipInfo(trackIndex, right - 1);
    auto rightInfo = m_model.getClipInfo(trackIndex, right);
    if (!leftInfo || !rightInfo)
        return false;
    // About a third of a second on each side by default, like short-form
    // edits; the Effects panel's Speed setting changes it.
    const double seconds = Settings.timelineCutTransitionLength();
    int n = qRound(MLT.profile().fps() * (style == "dip" ? seconds * 1.5 : seconds));
    n = qMin(n, leftInfo->frame_count / 2);
    n = qMin(n, rightInfo->frame_count / 2);
    if (n < 2) {
        emit showStatusMessage(tr("The clips are too short for a transition"));
        return false;
    }
    auto command = new Timeline::AddCutEffectsCommand(m_model, name);
    const QString id = QUuid::createUuid().toString();
    for (bool incoming : {false, true}) {
        const int frames = incoming ? rightInfo->frame_count : leftInfo->frame_count;
        for (auto f : cutEffects(style, !incoming, frames, n, MLT.profile().dar())) {
            limitToActiveRange(f, MLT.profile().fps());
            f["shotcut:pattiCut"] = id;
            f["shotcut:pattiIncoming"] = incoming ? "1" : "0";
            f["shotcut:pattiStyle"] = style;
            f["shotcut:pattiFrames"] = QString::number(n);
            command->addFilter(trackIndex, incoming ? right : right - 1, f);
        }
    }
    MAIN.undoStack()->push(command);
    emit showStatusMessage(tr("%1 transition added at the cut").arg(name));
    return true;
}

// Patti'studio: Delete in an open effect menu must never delete the clip.
class ClipEffectMenu : public QMenu
{
public:
    using QMenu::QMenu;
    QAction *removeAction{nullptr};
    QAction *deleted{nullptr};

    bool event(QEvent *event) override
    {
        if ((event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
            && static_cast<QKeyEvent *>(event)->key() == Qt::Key_Delete) {
            event->accept();
            if (event->type() == QEvent::KeyPress) {
                deleted = removeAction ? removeAction : activeAction();
                close();
            }
            return true;
        }
        return QMenu::event(event);
    }
};

void TimelineDock::editClipEffects(int trackIndex, int clipIndex)
{
    if (isTrackLocked(trackIndex))
        return;
    auto clip = producerForClip(trackIndex, clipIndex);
    if (!clip.is_valid())
        return;
    setCurrentTrack(trackIndex);
    setSelection({QPoint(clipIndex, trackIndex)});
    emitSelectedFromSelection();
    auto controller = MAIN.filterController();
    auto model = controller->attachedModel();
    if (!model || !model->producer() || model->producer()->get_service() != clip.get_service())
        return;
    ClipEffectMenu menu(this);
    auto controls = menu.addAction(tr("Effect Controls"));
    QMap<QAction *, int> rows;
    for (int row = 0; row < model->rowCount(); ++row) {
        QScopedPointer<Mlt::Service> service(model->getService(row));
        if (!service)
            continue;
        const auto id = QString::fromUtf8(service->get(kShotcutFilterProperty));
        if (id != "pattistudioBlurIn" && id != "pattistudioBlurOut" && id != "pattistudioFlashIn"
            && id != "pattistudioFlashOut" && id != "pattistudioBeatLoop"
            && id != "pattistudioGlideIn" && id != "pattistudioGlideOut"
            && id != "pattistudioSnapIn" && id != "pattistudioSnapOut")
            continue;
        rows.insert(menu.addAction(tr("%1 — Edit duration (Del to remove)").arg(model->name(row))), row);
    }
    if (rows.isEmpty()) {
        emit filteredClicked();
        return;
    }
    auto chosen = menu.exec(QCursor::pos());
    if (menu.deleted)
        chosen = menu.deleted;
    if (chosen == controls && !menu.deleted)
        emit filteredClicked();
    if (!rows.contains(chosen) || !model->producer() || isTrackLocked(trackIndex)
        || model->producer()->get_service() != clip.get_service())
        return;
    const int row = rows.value(chosen);
    if (menu.deleted)
        model->remove(row);
    else {
        emit filteredClicked();
        controller->setCurrentFilter(row);
    }
}

void TimelineDock::editCutMarker(int trackIndex, int right, const QString &id)
{
    if (id.isEmpty() || right < 1 || right >= clipCount(trackIndex) || isTrackLocked(trackIndex))
        return;
    auto leftInfo = m_model.getClipInfo(trackIndex, right - 1);
    auto rightInfo = m_model.getClipInfo(trackIndex, right);
    if (!leftInfo || !rightInfo)
        return;
    auto styleFor = [&id](Mlt::Producer *p, bool incoming) -> QString {
        for (int i = 0; p && i < p->filter_count(); ++i) {
            QScopedPointer<Mlt::Filter> f(p->filter(i));
            if (f && QString::fromUtf8(f->get("shotcut:pattiCut")) == id
                && bool(f->get_int("shotcut:pattiIncoming")) == incoming)
                return QString::fromUtf8(f->get("shotcut:pattiStyle"));
        }
        return {};
    };
    const QString style = styleFor(rightInfo->producer, true);
    if (style.isEmpty() || styleFor(leftInfo->producer, false) != style) {
        emit showStatusMessage(tr("The cut has moved. Edit each half in Effect Controls."));
        return;
    }
    ClipEffectMenu menu(this);
    auto fast = menu.addAction(tr("Fast"));
    menu.addAction(tr("Normal"));
    auto slow = menu.addAction(tr("Slow"));
    auto remove = menu.addAction(tr("Remove transition\tDel"));
    menu.removeAction = remove;
    auto chosen = menu.exec(QCursor::pos());
    if (menu.deleted)
        chosen = remove;
    if (!chosen || isTrackLocked(trackIndex))
        return;
    const double seconds = chosen == fast ? .16 : chosen == slow ? .6 : .33;
    const int n = qMin(qMin(leftInfo->frame_count, rightInfo->frame_count) / 2,
                       qRound(MLT.profile().fps() * seconds * (style == "dip" ? 1.5 : 1.)));
    if (chosen != remove && n < 2)
        return;
    auto command = new Timeline::AddCutEffectsCommand(m_model, style);
    command->setText(chosen == remove ? tr("Remove transition") : tr("Change transition speed"));
    for (bool incoming : {false, true}) {
        const int index = incoming ? right : right - 1;
        command->addFilter(trackIndex, index, {{"_pattistudio:removeCut", id}});
        if (chosen != remove) {
            const int frames = incoming ? rightInfo->frame_count : leftInfo->frame_count;
            for (auto f : cutEffects(style, !incoming, frames, n, MLT.profile().dar())) {
                limitToActiveRange(f, MLT.profile().fps());
                f["shotcut:pattiCut"] = id;
                f["shotcut:pattiIncoming"] = incoming ? "1" : "0";
                f["shotcut:pattiStyle"] = style;
                f["shotcut:pattiFrames"] = QString::number(n);
                command->addFilter(trackIndex, index, f);
            }
        }
    }
    setSelection();
    MAIN.undoStack()->push(command);
}

bool TimelineDock::applyDefaultTransition(int trackIndex, int position)
{
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (position < 0)
        position = m_position;
    if (trackIndex < 0 || trackIndex >= m_model.trackList().size() || isTrackLocked(trackIndex)) {
        emit showStatusMessage(tr("Select an unlocked track first"));
        return false;
    }
    if (!Settings.timelineAllowTransitions()) {
        emit showStatusMessage(tr("Transitions are turned off in the timeline settings"));
        return false;
    }
    const int right = nearestCut(trackIndex, position);
    if (right < 0) {
        emit showStatusMessage(tr("Move the playhead near a cut between two clips"));
        return false;
    }
    const int left = right - 1;
    auto leftInfo = m_model.getClipInfo(trackIndex, left);
    auto rightInfo = m_model.getClipInfo(trackIndex, right);
    if (!leftInfo || !rightInfo)
        return false;
    // One second, but never more than half of either clip.
    int duration = qRound(MLT.profile().fps());
    duration = qMin(duration, leftInfo->frame_count / 2);
    duration = qMin(duration, rightInfo->frame_count / 2);
    if (duration < 2) {
        emit showStatusMessage(tr("The clips are too short for a transition"));
        return false;
    }

    // Prefer unused media after the left clip, then before the right clip;
    // otherwise overlap the right clip onto the left one (ripple).
    if (m_model.addTransitionByTrimOutValid(trackIndex, left, -duration)) {
        MAIN.undoStack()->push(
            new Timeline::AddTransitionByTrimOutCommand(m_model, trackIndex, left, -duration, 0));
        m_model.notifyClipIn(trackIndex, left + 2);
    } else if (m_model.addTransitionByTrimInValid(trackIndex, right, -duration)) {
        MAIN.undoStack()->push(
            new Timeline::AddTransitionByTrimInCommand(*this, trackIndex, right, -duration, 0));
        m_model.notifyClipOut(trackIndex, left);
    } else {
        auto command = new Timeline::AddTransitionCommand(*this,
                                                          trackIndex,
                                                          right,
                                                          rightInfo->start - duration,
                                                          true);
        MAIN.undoStack()->push(command);
        if (command->getTransitionIndex() < 0) {
            emit showStatusMessage(tr("Could not add a transition here"));
            return false;
        }
    }
    // The new transition sits between the two clips.
    if (isTransition(trackIndex, left + 1))
        setSelection(QList<QPoint>() << QPoint(left + 1, trackIndex));
    emit showStatusMessage(tr("Dissolve added (%1 frames). Select it to change the type.")
                               .arg(duration));
    return true;
}

/*!
    \qmlmethod void TimelineDock::applyFilterAt(int trackIndex, int position, string filterId)
    \brief Patti'studio: applies the effect \a filterId to the clip under
    \a position on \a trackIndex (drag an effect onto a clip).
*/
void TimelineDock::applyFilterAt(int trackIndex, int position, const QString &filterId)
{
    LOG_INFO() << "applyFilterAt" << trackIndex << position << filterId;
    if (filterId.isEmpty() || trackIndex < 0 || trackIndex >= m_model.trackList().size())
        return;
    QScopedPointer<Mlt::Producer> track(
        m_model.tractor()->track(m_model.trackList().at(trackIndex).mlt_index));
    if (!track || !track->is_valid())
        return;
    Mlt::Playlist playlist(*track);
    const int clipIndex = playlist.get_clip_index_at(qMax(0, position));
    if (clipIndex < 0 || clipIndex >= playlist.count() || isBlank(trackIndex, clipIndex)
        || isTransition(trackIndex, clipIndex)) {
        LOG_INFO() << "applyFilterAt: no clip at" << position << "index" << clipIndex;
        emit showStatusMessage(tr("Drop the effect on a clip"));
        return;
    }
    // A logo animation dropped on a video (not a picture) would blur and
    // shrink the whole video: the owner's logo goes above it instead.
    if (filterId.startsWith(QLatin1String("Patti'studio Logo "))
        && !isPictureClip(trackIndex, clipIndex)) {
        addLogoWithEffect(filterId, position);
        return;
    }
    setSelection({QPoint(clipIndex, trackIndex)});
    // The clip's filters load into Effect Controls after the selection change.
    QTimer::singleShot(150, this, [this, filterId, trackIndex, clipIndex, position]() {
        if (selection() != QList<QPoint>{QPoint(clipIndex, trackIndex)} || isTrackLocked(trackIndex))
            return;
        auto model = MAIN.filterController()->attachedModel();
        LOG_INFO() << "applyFilterAt: adding" << filterId << "producer valid"
                   << (model && model->producer() && model->producer()->is_valid());
        auto clip = producerForClip(trackIndex, clipIndex);
        if (model && model->producer() && clip.is_valid()
            && model->producer()->get_service() == clip.get_service()) {
            // Combo presets (logo animations, sounds) start where the effect was dropped.
            model->setComboAnchor(position);
            model->addById(filterId);
            model->setComboAnchor(-1);
            if (auto dock = MAIN.findChild<QDockWidget *>("FiltersDock")) {
                dock->show();
                dock->raise();
            }
        }
    });
}

/*!
    \brief Patti'studio Gaming Toolkit: adds a graphic layer (a transparent
    clip with the toolkit filter \a service on it) above the video at the
    playhead, selects it and opens the filter in Effect Controls, so it can
    be drawn on the player and edited at once. Returns false if nothing was
    added.
*/
bool TimelineDock::addToolkitLayer(const QString &service,
                                   const QString &filterName,
                                   const QString &caption,
                                   double seconds,
                                   const QMap<QString, QString> &properties)
{
    if (!isMultitrackValid()) {
        emit showStatusMessage(tr("Open or create a project with a timeline first."));
        return false;
    }
    const int frames = qMax(1, qRound(seconds * MLT.profile().fps()));
    Mlt::Producer producer(MLT.profile(), "color", "#00000000");
    Mlt::Filter filter(MLT.profile(), service.toUtf8().constData());
    if (!producer.is_valid() || !filter.is_valid()) {
        emit showStatusMessage(tr("%1 is not available: the Patti'studio effects module is missing. "
                                  "Reinstall Patti'studio.").arg(caption));
        return false;
    }
    producer.set("length", frames);
    producer.set_in_and_out(0, frames - 1);
    producer.set("mlt_image_format", "rgba");
    producer.set(kShotcutCaptionProperty, caption.toUtf8().constData());
    producer.set("pattistudio:toolkit", service.toUtf8().constData());
    filter.set(kShotcutFilterProperty, filterName.toUtf8().constData());
    for (auto it = properties.cbegin(); it != properties.cend(); ++it)
        filter.set(it.key().toUtf8().constData(), it.value().toUtf8().constData());
    filter.set_in_and_out(0, frames - 1);
    producer.attach(filter);
    int track = -1;
    const int position = m_position;
    if (!addOverlayAt(MLT.XML(&producer), position, frames, &track) || track < 0)
        return false;
    const int index = clipIndexAtPosition(track, position);
    if (index < 0)
        return true;
    setCurrentTrack(track);
    setSelection({QPoint(index, track)});
    emitSelectedFromSelection();
    // The clip's filters load into Effect Controls after the selection
    // change; then open this one so its drawing tools show on the player.
    QTimer::singleShot(200, this, [this, service, track, index]() {
        if (selection() != QList<QPoint>{QPoint(index, track)})
            return;
        auto controller = MAIN.filterController();
        auto model = controller->attachedModel();
        for (int row = 0; row < model->rowCount(); ++row) {
            QScopedPointer<Mlt::Service> s(model->getService(row));
            if (s && QString::fromUtf8(s->get("mlt_service")) == service) {
                emit filteredClicked();
                controller->setCurrentFilter(row);
                break;
            }
        }
    });
    return true;
}

bool TimelineDock::isPictureClip(int trackIndex, int clipIndex)
{
    auto clip = producerForClip(trackIndex, clipIndex);
    if (!clip.is_valid())
        return false;
    Mlt::Producer parent(clip.is_cut() ? clip.parent() : clip);
    const QString service = QString::fromLatin1(parent.get("mlt_service"));
    return service == QLatin1String("qimage") || service == QLatin1String("pixbuf");
}

/*!
    \brief Patti'studio: puts the owner's logo (chosen once, shared with
    Pattimage) on a track above the video at \a position with the logo
    animation \a filterId on it. Asks for the logo the first time.
*/
bool TimelineDock::addLogoWithEffect(const QString &filterId, int position)
{
    if (!isMultitrackValid())
        return false;
    QString logo = BrandLogo::path();
    if (logo.isEmpty()) {
        logo = QFileDialog::getOpenFileName(this,
                                            tr("Choose your logo"),
                                            QDir::homePath(),
                                            tr("Images (*.png *.webp *.jpg *.jpeg)"));
        if (logo.isEmpty())
            return false;
        BrandLogo::setPath(logo);
    }
    const QString file = BrandLogo::preparedFile(logo);
    Mlt::Producer producer(MLT.profile(), file.toUtf8().constData());
    if (file.isEmpty() || !producer.is_valid()) {
        emit showStatusMessage(tr("Could not read your logo: %1").arg(logo));
        return false;
    }
    const bool watermark = filterId.endsWith(QLatin1String("Corner Watermark"));
    const int frames = qRound(MLT.profile().fps() * (watermark ? 20.0 : 3.0));
    producer.set("length", frames);
    producer.set_in_and_out(0, frames - 1);
    int track = -1;
    if (!addOverlayAt(MLT.XML(&producer), position, frames, &track) || track < 0)
        return false;
    applyFilterAt(track, position, filterId);
    emit showStatusMessage(tr("Your logo is on the timeline at the playhead with the animation. "
                              "The My Logo card in Effects changes it."));
    return true;
}

bool TimelineDock::applyFrameAt(int trackIndex, int position, const QString &key)
{
    if (key.isEmpty() || !isMultitrackValid())
        return false;
    if (trackIndex >= 0 && trackIndex < m_model.trackList().size()) {
        QScopedPointer<Mlt::Producer> track(
            m_model.tractor()->track(m_model.trackList().at(trackIndex).mlt_index));
        if (track && track->is_valid()) {
            Mlt::Playlist playlist(*track);
            const int clipIndex = playlist.get_clip_index_at(qMax(0, position));
            if (clipIndex >= 0 && clipIndex < playlist.count() && !isBlank(trackIndex, clipIndex)
                && !isTransition(trackIndex, clipIndex))
                return applyFrameToClip(trackIndex, clipIndex, key);
        }
    }
    return addFrameLayer(key, position);
}

bool TimelineDock::addFrameLayer(const QString &key, int position)
{
    auto elements = MAIN.findChild<ElementsDock *>();
    const QString path = FrameEffect::lottieForLayer(key);
    std::unique_ptr<QMimeData> mime(elements && !path.isEmpty() ? elements->overlayMimeData(path)
                                                                : nullptr);
    if (mime && addOverlayAt(QString::fromUtf8(mime->data(Mlt::XmlMimeType)), qMax(0, position))) {
        emit showStatusMessage(
            tr("%1 added as its own layer over the whole video").arg(FrameEffect::nameOf(key)));
        return true;
    }
    emit showStatusMessage(tr("Could not add %1").arg(FrameEffect::nameOf(key)));
    return false;
}

bool TimelineDock::applyFrameToClip(int trackIndex, int clipIndex, const QString &key)
{
    if (isTrackLocked(trackIndex))
        return false;
    auto clip = producerForClip(trackIndex, clipIndex);
    if (!clip.is_valid())
        return false;
    QString error;
    const QString source = FrameEffect::lottieForClip(key, clip, &error);
    auto elements = MAIN.findChild<ElementsDock *>();
    // Copied into the project folder like any overlay, so the project moves with it.
    std::unique_ptr<QMimeData> mime(elements && !source.isEmpty() ? elements->overlayMimeData(source)
                                                                  : nullptr);
    const QString path = mime && !mime->urls().isEmpty() ? mime->urls().first().toLocalFile()
                                                         : source;
    if (path.isEmpty()) {
        emit showStatusMessage(error.isEmpty() ? tr("Could not make %1").arg(FrameEffect::nameOf(key))
                                               : error);
        return false;
    }
    const QString name = FrameEffect::nameOf(key);
    Mlt::Producer parent(clip.is_cut() ? clip.parent() : clip);
    const QString service = QString::fromLatin1(parent.get("mlt_service"));
    const bool picture = service == QLatin1String("qimage") || service == QLatin1String("pixbuf");
    setSelection({QPoint(clipIndex, trackIndex)});
    // The clip's filters load into Effect Controls after the selection change.
    QTimer::singleShot(150, this, [this, path, name, picture, trackIndex, clipIndex]() {
        if (selection() != QList<QPoint>{QPoint(clipIndex, trackIndex)})
            return;
        auto model = MAIN.filterController()->attachedModel();
        auto clip = producerForClip(trackIndex, clipIndex);
        if (!model || !model->producer() || !clip.is_valid()
            || model->producer()->get_service() != clip.get_service())
            return;
        // Patti'studio: the frame goes round the picture, so it must come
        // before anything that places the picture on the screen (owner
        // report 2026-12-16: a frame on a scaled PNG went round the screen).
        int placeRow = -1;
        for (int row = 0; row < model->rowCount() && placeRow < 0; ++row) {
            QScopedPointer<Mlt::Service> filter(model->getService(row));
            if (filter && filter->is_valid() && FrameEffect::movesPicture(*filter))
                placeRow = row;
        }
        const QString xml = FrameEffect::filterXml(path, name, picture && placeRow < 0);
        const int before = model->rowCount();
        MAIN.undoStack()->push(new Filter::PasteCommand(*model, xml));
        if (placeRow >= 0 && model->rowCount() > before)
            model->move(model->rowCount() - 1, placeRow);
        emit showStatusMessage(tr("%1 added round this clip").arg(name));
    });
    return true;
}

bool TimelineDock::isRangeFree(int trackIndex, int position, int length)
{
    if (trackIndex < 0 || trackIndex >= m_model.trackList().size())
        return false;
    QScopedPointer<Mlt::Producer> track(
        m_model.tractor()->track(m_model.trackList().at(trackIndex).mlt_index));
    if (!track || !track->is_valid())
        return false;
    Mlt::Playlist playlist(*track);
    const int count = playlist.count();
    int start = playlist.get_clip_index_at(position);
    int end = playlist.get_clip_index_at(position + qMax(1, length) - 1);
    if (start >= count || position >= playlist.get_playtime())
        return true; // past the end of the track
    for (int i = qMax(0, start); i <= qMin(end, count - 1); ++i) {
        if (!playlist.is_blank(i))
            return false;
    }
    return true;
}

// Patti'studio: both the media bin and Explorer can deliver a playlist.
static bool audioOnlyDrop(const QString &xml)
{
    QXmlStreamReader reader(xml);
    bool found = false;
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement())
            continue;
        if (reader.name() == QStringLiteral("tractor"))
            return false;
        if (reader.name() != QStringLiteral("producer") && reader.name() != QStringLiteral("chain"))
            continue;
        bool audio = false, audioFile = false;
        int video = -2;
        while (reader.readNextStartElement()) {
            if (reader.name() != QStringLiteral("property")) {
                reader.skipCurrentElement();
                continue;
            }
            const auto key = reader.attributes().value("name").toString();
            const auto value = reader.readElementText();
            if (key == "video_index")
                video = value.toInt();
            if (key == "audio_index" && value.toInt() >= 0)
                audio = true;
            if (key == "resource" || key == "warp_resource") {
                static const QStringList extensions{"mp3", "wav", "aac", "m4a", "flac", "ogg", "opus", "aiff"};
                audioFile = extensions.contains(QFileInfo(value).suffix().toLower());
            }
        }
        if (video >= 0 || !(audioFile || (audio && video == -1)))
            return false;
        found = true;
    }
    return found && !reader.hasError();
}

void TimelineDock::insertOrOverwriteDrop(int trackIndex, int position, const QString &xml)
{
    // Patti'studio (owner report 2026-12-09): a Stickers graphic, text or
    // transition dropped onto a video clip goes above it as an overlay
    // (Premiere: the track above), not into the video's own track; a sound
    // goes to an audio track.
    const bool element = xml.contains("pattistudio:element");
    const bool sound = element ? xml.contains(">sound</property>") : audioOnlyDrop(xml);
    if (sound && m_model.trackList().isEmpty())
        trackIndex = addAudioTrack();
    if ((element || sound) && trackIndex >= 0
        && trackIndex < m_model.trackList().size()) {
        Mlt::Producer dropped(MLT.profile(), "xml-string", xml.toUtf8().constData());
        const int length = dropped.is_valid() ? dropped.get_playtime() : 1;
        const bool onAudio = m_model.trackList().at(trackIndex).type == AudioTrackType;
        int target = trackIndex;
        if (sound && (!onAudio || isTrackLocked(trackIndex) || !isRangeFree(trackIndex, position, length))) {
            target = -1;
            for (int i = 0; i < m_model.trackList().size(); ++i) {
                if (m_model.trackList().at(i).type == AudioTrackType && !isTrackLocked(i)
                    && isRangeFree(i, position, length)) {
                    target = i;
                    break;
                }
            }
            if (target < 0)
                target = addAudioTrack();
        } else if (!sound && (onAudio || !isRangeFree(trackIndex, position, length))) {
            // Nearest free video track above (lower index = higher track).
            int start = trackIndex;
            if (onAudio) {
                start = -1;
                for (int i = m_model.trackList().size() - 1; i >= 0; --i) {
                    if (m_model.trackList().at(i).type == VideoTrackType) {
                        start = i + 1;
                        break;
                    }
                }
            }
            target = -1;
            for (int i = start - 1; i >= 0; --i) {
                if (m_model.trackList().at(i).type == VideoTrackType && isRangeFree(i, position, length)) {
                    target = i;
                    break;
                }
            }
            if (target < 0) {
                addVideoTrack(); // new top track, index 0
                target = 0;
            }
        }
        if (target != trackIndex) {
            setCurrentTrack(target);
            emit showStatusMessage(sound ? tr("Sound placed on an audio track")
                                         : tr("Placed above the video as an overlay"));
        }
        trackIndex = target;
    }
    auto autoAddTracks = Settings.timelineAutoAddTracks();
    auto emptyTimeline = m_model.trackList().size() == 0;
    Settings.setTimelineAutoAddTracks(false);
    if (Settings.timelineRipple()) {
        insert(trackIndex, position, xml, false);
    } else {
        overwrite(trackIndex, position, xml, false);
    }
    Settings.setTimelineAutoAddTracks(autoAddTracks);
    if (autoAddTracks) {
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (emptyTimeline)
            addAudioTrack();
        m_model.checkForEmptyTracks(trackIndex);
    }
}

void TimelineDock::freezeFrame()
{
    auto clipIndex = -1;
    auto trackIndex = currentTrack();
    if (selection().isEmpty()) {
        chooseClipAtPosition(m_position, trackIndex, clipIndex);
        if (trackIndex < 0 || clipIndex < 0) {
            return;
        } else if (isBlank(trackIndex, clipIndex)) {
            return;
        } else if (isTransition(trackIndex, clipIndex)) {
            emit showStatusMessage(tr("You cannot freeze a frame of a transition."));
            return;
        }
    } else {
        auto &selected = selection().first();
        trackIndex = selected.y();
        clipIndex = selected.x();
        if (trackIndex < 0)
            trackIndex = currentTrack();
        if (clipIndex < 0)
            clipIndex = clipIndexAtPlayhead(trackIndex);
    }
    Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);

    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (info && m_position >= info->start && m_position < info->start + info->frame_count) {
        std::unique_ptr<Mlt::Link> linkExists(MLT.getLink("timeremap", info->producer));
        if (linkExists
            || !QString::fromLatin1(info->producer->get("mlt_service")).startsWith("avformat")) {
            emit showStatusMessage(tr("Freeze Frame is not available."));
            return;
        }

        setCurrentTrack(trackIndex);

        QString xml = MLT.XML(info->producer);
        Mlt::Producer p(MLT.profile(), "xml-string", xml.toUtf8().constData());
        const auto fps = qRound(MLT.profile().fps());

        info->frame_in += m_position - info->start;
        info->frame_out = info->frame_in + fps - 1;
        p.set("length", p.frames_to_time(qRound(MLT.profile().fps() * 3600 * 4), mlt_time_clock));
        p.set_in_and_out(info->frame_in, info->frame_out);
        MLT.adjustFilters(p);

        Mlt::Link link("timeremap");
        link.set_profile(MLT.profile());
        link.set(kShotcutFilterProperty, "speedForward");
        link.set_in_and_out(info->frame_in, info->frame_out);
        link.anim_set("speed_map", 0, 0, 0, mlt_keyframe_discrete);
        link.set("pattistudio:freeze", 1);

        // Patti'studio (owner report 2026-12-17: Freeze Frame gave a black
        // picture): a clip that came from a project file or a template can be
        // a plain avformat producer rather than the chain MLT.open() makes, and
        // Mlt::Chain(p) of a plain producer is not valid, so nothing showed.
        // Wrap it in a chain the way MLT.open() does
        // (tests/engine/check_freeze_frame.cpp).
        std::unique_ptr<Mlt::Chain> wrapped;
        if (p.type() == mlt_service_chain_type) {
            wrapped.reset(new Mlt::Chain(p));
        } else {
            wrapped.reset(new Mlt::Chain(MLT.profile()));
            wrapped->set_source(p);
            wrapped->attach_normalizers();
            int i = 0;
            std::unique_ptr<Mlt::Filter> filter(p.filter(i));
            while (filter && filter->is_valid()) {
                if (Util::isUserFilter(filter.get())) {
                    p.detach(*filter);
                    wrapped->Service::attach(*filter);
                } else {
                    ++i;
                }
                filter.reset(p.filter(i));
            }
            wrapped->set("length", p.get("length"));
            wrapped->set_in_and_out(info->frame_in, info->frame_out);
        }
        if (!wrapped->is_valid()) {
            emit showStatusMessage(tr("Freeze Frame is not available."));
            return;
        }
        Mlt::Chain &chain = *wrapped;
        chain.attach(link);
        int normalizerCount = 0;
        for (int i = 0; i < chain.link_count(); i++) {
            std::unique_ptr<Mlt::Link> link{chain.link(i)};
            if (link->is_valid() && link->get_int("_loader")) {
                normalizerCount++;
            } else {
                break;
            }
        }
        chain.move_link(chain.link_count() - 1, normalizerCount);

        MAIN.undoStack()->beginMacro(tr("Insert Freeze Frame"));
        insert(-1, m_position, MLT.XML(&chain), false);
        MAIN.undoStack()->endMacro();
    } else {
        emit showStatusMessage(tr("The play head is not over the selected clip."));
    }
}

void TimelineDock::onLoopChanged(int start, int end)
{
    if (MLT.isMultitrack()) {
        m_loopStart = start;
        m_loopEnd = end;
    } else {
        m_loopStart = -1;
        m_loopEnd = -1;
    }
    emit loopChanged();
}

/*!
    \qmlmethod void TimelineDock::setTrackName(int trackIndex, string value)
    \brief Renames the track at \a trackIndex to \a value.
*/

void TimelineDock::setTrackName(int trackIndex, const QString &value)
{
    MAIN.undoStack()->push(new Timeline::NameTrackCommand(m_model, trackIndex, value));
}

/*!
    \qmlmethod void TimelineDock::toggleTrackMute(int trackIndex)
    \brief Toggles mute on the track at \a trackIndex.
*/

void TimelineDock::toggleTrackMute(int trackIndex)
{
    MAIN.undoStack()->push(new Timeline::MuteTrackCommand(m_model, trackIndex));
}

/*!
    \qmlmethod void TimelineDock::toggleOtherTracksMute(int trackIndex)
    \brief Mutes all tracks except \a trackIndex (solo), or unmutes all if already soloed.
*/

void TimelineDock::toggleOtherTracksMute(int trackIndex)
{
    int trackCount = m_model.rowCount();
    if (trackCount == 1 || trackIndex < 0 || trackIndex >= trackCount) {
        return;
    }
    MAIN.undoStack()->beginMacro(tr("Toggle other tracks mute"));
    for (int otherTrackIndex = 0; otherTrackIndex < trackCount; otherTrackIndex++) {
        if (otherTrackIndex != trackIndex) {
            MAIN.undoStack()->push(new Timeline::MuteTrackCommand(m_model, otherTrackIndex));
        }
    }
    MAIN.undoStack()->endMacro();
}

bool TimelineDock::setTrackGain(int trackIndex, double gain)
{
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return false;
    }
    if (trackIndex < 0 || trackIndex >= m_model.rowCount())
        return false;

    MAIN.undoStack()->push(new Timeline::ChangeTrackGainCommand(m_model, trackIndex, gain));
    emit gainChanged(gain);
    return true;
}

/*!
    \qmlmethod void TimelineDock::toggleTrackHidden(int trackIndex)
    \brief Toggles visibility of the video track at \a trackIndex.
*/

void TimelineDock::toggleTrackHidden(int trackIndex)
{
    MAIN.undoStack()->push(new Timeline::HideTrackCommand(m_model, trackIndex));
}

/*!
    \qmlmethod void TimelineDock::toggleOtherTracksHidden(int trackIndex)
    \brief Hides all video tracks except \a trackIndex, or shows all if already in that state.
*/

void TimelineDock::toggleOtherTracksHidden(int trackIndex)
{
    int trackCount = m_model.rowCount();
    if (trackCount == 1 || trackIndex < 0 || trackIndex >= trackCount) {
        return;
    }
    MAIN.undoStack()->beginMacro(tr("Toggle other tracks hidden"));
    for (int otherTrackIndex = 0; otherTrackIndex < trackCount; otherTrackIndex++) {
        if (otherTrackIndex != trackIndex
            && m_model.trackList().at(otherTrackIndex).type == VideoTrackType) {
            MAIN.undoStack()->push(new Timeline::HideTrackCommand(m_model, otherTrackIndex));
        }
    }
    MAIN.undoStack()->endMacro();
}

/*!
    \qmlmethod void TimelineDock::setTrackComposite(int trackIndex, bool composite)
    \brief Sets whether the video track at \a trackIndex composites (\a composite) over lower tracks.
*/

void TimelineDock::setTrackComposite(int trackIndex, bool composite)
{
    MAIN.undoStack()->push(new Timeline::CompositeTrackCommand(m_model, trackIndex, composite));
}

/*!
    \qmlmethod void TimelineDock::setTrackLock(int trackIndex, bool lock)
    \brief Locks (\a lock = \c true) or unlocks the track at \a trackIndex.
*/

void TimelineDock::setTrackLock(int trackIndex, bool lock)
{
    MAIN.undoStack()->push(new Timeline::LockTrackCommand(m_model, trackIndex, lock));
}

/*!
    \qmlmethod bool TimelineDock::moveClip(int fromTrack, int toTrack, int clipIndex, int position, bool ripple)
    \brief Moves the clip at (\a fromTrack, \a clipIndex) to \a position on \a toTrack.
    If \a ripple is \c true, downstream clips shift to fill the gap. Returns \c true on success.
*/

/*!
    \qmlmethod bool TimelineDock::moveClipToNewTrack(int fromTrack, int clipIndex, int position, bool above)
    \brief Patti'studio: moves a clip onto a new video track added above the top
    track (\a above) or a new audio track added below the bottom track, as one
    undo step. Returns false and undoes the new track if the move fails.
*/

bool TimelineDock::moveClipToNewTrack(int fromTrack, int clipIndex, int position, bool above)
{
    if (fromTrack < 0 || fromTrack >= m_model.trackList().size() || clipIndex < 0)
        return false;
    auto moving = selection();
    if (!moving.contains(QPoint(clipIndex, fromTrack)))
        moving = {QPoint(clipIndex, fromTrack)};
    MAIN.undoStack()->beginMacro(above ? tr("Move clip to new video track")
                                       : tr("Move clip to new audio track"));
    int toTrack;
    if (above) {
        addVideoTrack(); // inserted at the top, so the source track index moves down by one
        toTrack = 0;
        fromTrack += 1;
    } else {
        toTrack = addAudioTrack();
    }
    // Patti'studio: adding the top track shifts every source row by one.
    if (above)
        for (auto &point : moving)
            point.ry()++;
    setSelection(moving);
    m_moveClipSynchronously = true;
    const bool ok = moveClip(fromTrack, toTrack, clipIndex, position, false);
    m_moveClipSynchronously = false;
    MAIN.undoStack()->endMacro();
    if (!ok)
        MAIN.undoStack()->undo();
    return ok;
}

bool TimelineDock::moveClip(int fromTrack, int toTrack, int clipIndex, int position, bool ripple)
{
    const int tracks = m_model.trackList().size();
    if (fromTrack < 0 || fromTrack >= tracks || toTrack < 0 || toTrack >= tracks
        || clipIndex < 0 || clipIndex >= clipCount(fromTrack))
        return false;
    if (!selection().contains(QPoint(clipIndex, fromTrack)))
        setSelection({QPoint(clipIndex, fromTrack)});
    for (const auto &point : selection()) {
        const int dest = point.y() + toTrack - fromTrack;
        if (dest < 0 || dest >= tracks) {
            emit showStatusMessage(tr("The selection extends beyond the available tracks."));
            return false;
        }
    }
    {
        int length = 0;
        int i = m_model.trackList().at(fromTrack).mlt_index;
        QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
        if (track->is_valid()) {
            Mlt::Playlist playlist(*track.data());
            length = playlist.clip_length(clipIndex);
        }
        i = m_model.trackList().at(toTrack).mlt_index;
        track.reset((m_model.tractor()->track(i)));
        if (track->is_valid()) {
            Mlt::Playlist playlist(*track.data());
            if (m_model.isTransition(playlist, playlist.get_clip_index_at(position))
                || m_model.isTransition(playlist,
                                        playlist.get_clip_index_at(position + length - 1))) {
                return false;
            }
            if (!ripple && !Settings.timelineAllowTransitions()) {
                int startIdx = playlist.get_clip_index_at(position);
                int endIdx = playlist.get_clip_index_at(position + length - 1);
                for (int idx = startIdx; idx <= endIdx; idx++) {
                    if (idx >= 0 && idx < playlist.count() && !playlist.is_blank(idx)) {
                        if (selection().contains(QPoint(idx, toTrack)))
                            continue;
                        return false;
                    }
                }
            }
        }
    }
    if (selection().size() <= 1 && Settings.timelineAllowTransitions()
        && m_model.addTransitionValid(fromTrack, toTrack, clipIndex, position, ripple)) {
        emit transitionAdded(fromTrack, clipIndex, position, ripple);
        if (m_updateCommand)
            m_updateCommand->setPosition(toTrack, clipIndex, position);
    } else if (selection().size() <= 1 && Settings.timelineAllowTransitions()
               && m_model.transitionOverlapValid(fromTrack, toTrack, clipIndex, position, ripple)) {
        emit showStatusMessage(tr("You cannot make a transition with an adjustment clip."));
        return false;
    } else {
        // Check for locked tracks
        auto trackDelta = toTrack - fromTrack;
        for (const auto &clip : selection()) {
            auto trackIndex = clip.y() + trackDelta;
            if (isTrackLocked(clip.y())) {
                emit warnTrackLocked(clip.y());
                return false;
            }
            if (isTrackLocked(trackIndex)) {
                emit warnTrackLocked(trackIndex);
                return false;
            }
        }

        // Workaround bug #326 moving clips between tracks stops allowing drag-n-drop
        // into Timeline, which appeared with Qt 5.6 upgrade.
        if (m_moveClipSynchronously)
            onClipMoved(fromTrack, toTrack, clipIndex, position, ripple);
        else
            emit clipMoved(fromTrack, toTrack, clipIndex, position, ripple);
        if (m_updateCommand)
            m_updateCommand->setPosition(toTrack, clipIndex, position);
    }
    return true;
}

void TimelineDock::onClipMoved(int fromTrack, int toTrack, int clipIndex, int position, bool ripple)
{
    int n = selection().size();
    if (n > 0) {
        // determine the position delta
        for (const auto &clip : selection()) {
            if (clip.y() == fromTrack && clip.x() == clipIndex) {
                auto info = m_model.getClipInfo(clip.y(), clip.x());
                if (info) {
                    position -= info->start;
                    break;
                }
            }
        }
        // A move that nets no change has nothing to do or undo.
        if (toTrack == fromTrack && position == 0)
            return;
        auto command = new Timeline::MoveClipCommand(*this, toTrack - fromTrack, position, ripple);
        for (const auto &clip : selection()) {
            command->addClip(clip.y(), clip.x());
        }
        setSelection();
        if (fromTrack == toTrack)
            disconnect(&m_model, &MultitrackModel::noMoreEmptyTracks, this, nullptr);
        MAIN.undoStack()->push(command);
        if (fromTrack == toTrack)
            connect(&m_model,
                    &MultitrackModel::noMoreEmptyTracks,
                    this,
                    &TimelineDock::onNoMoreEmptyTracks,
                    Qt::QueuedConnection);
    }
}

bool TimelineDock::trimClipIn(
    int trackIndex, int clipIndex, int oldClipIndex, int delta, bool ripple, bool roll)
{
    emit trimStarted();
    // Patti'studio: a Freeze Frame clip lengthens without a crossfade into
    // the clip before it (see trimClipOut).
    if (!roll && !ripple && isFreezeClip(trackIndex, clipIndex))
        ripple = true;
    if (dynamic_cast<Timeline::RemoveTransitionByTrimInCommand *>(m_trimCommand.get())) {
        if (delta < 0) {
            // Do not trim past the removed transition
            return false;
        } else {
            // Untrimming - Restore the transition
            dynamic_cast<Timeline::RemoveTransitionByTrimInCommand *>(m_trimCommand.get())->undo();
            m_trimCommand.release();
            m_undoHelper.release();
            delta += m_trimDelta;
            m_trimDelta = 0;
            clipIndex += 1;
        }
    }
    if (!ripple && !roll && m_model.addTransitionByTrimInValid(trackIndex, clipIndex, delta)) {
        if (!Settings.timelineAllowTransitions())
            return false;
        clipIndex = m_model.addTransitionByTrimIn(trackIndex, clipIndex, delta);
        m_transitionDelta += delta;
        m_trimCommand.reset(new Timeline::AddTransitionByTrimInCommand(*this,
                                                                       trackIndex,
                                                                       clipIndex - 1,
                                                                       m_transitionDelta,
                                                                       m_trimDelta,
                                                                       false));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex, -1);
    } else if (!ripple && !roll
               && m_model.removeTransitionByTrimInValid(trackIndex, clipIndex, delta)) {
        Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
        std::unique_ptr<Mlt::ClipInfo> clipInfo = m_model.getClipInfo(trackIndex, clipIndex - 1);
        QString xml = MLT.XML(clipInfo->producer);
        m_model.liftClip(trackIndex, clipIndex - 1);
        if (delta < 0) {
            m_model.trimClipIn(trackIndex, clipIndex, -clipInfo->length, false, false);
            m_trimDelta += -clipInfo->length;
        } else if (delta > 0) {
            m_model.trimClipOut(trackIndex, clipIndex - 2, -clipInfo->length, false, false);
            m_transitionDelta = 0;
        }
        m_trimCommand.reset(new Timeline::RemoveTransitionByTrimInCommand(m_model,
                                                                          trackIndex,
                                                                          clipIndex - 1,
                                                                          m_trimDelta,
                                                                          xml,
                                                                          false));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex - 1, -1);
    } else if (!ripple && !roll && m_model.trimTransitionOutValid(trackIndex, clipIndex, delta)) {
        m_model.trimTransitionOut(trackIndex, clipIndex, delta);
        m_trimDelta += delta;
        m_trimCommand.reset(new Timeline::TrimTransitionOutCommand(m_model,
                                                                   trackIndex,
                                                                   clipIndex,
                                                                   m_trimDelta,
                                                                   false));
    } else if (m_model.trimClipInValid(trackIndex, clipIndex, delta, ripple || roll)) {
        if (!m_undoHelper) {
            m_undoHelper.reset(new UndoHelper(m_model));
            if (ripple)
                m_undoHelper->setHints(UndoHelper::RestoreTracks);
            m_undoHelper->recordBeforeState(
                Settings.timelineRippleAllTracks() ? QSet<int>() : QSet<int>{trackIndex});
        }
        if (roll && delta < 0
            && m_model.trimClipOutValid(trackIndex, clipIndex - 1, -delta, false)) {
            m_model.trimClipOut(trackIndex, clipIndex - 1, -delta, false, false);
            clipIndex += 1; // A blank was added
        }
        clipIndex = m_model.trimClipIn(trackIndex,
                                       clipIndex,
                                       delta,
                                       ripple,
                                       Settings.timelineRippleAllTracks());
        if (roll && delta > 0
            && m_model.trimClipOutValid(trackIndex, clipIndex - 2, -delta, false)) {
            m_model.trimClipOut(trackIndex, clipIndex - 2, -delta, false, false);
        }

        m_trimDelta += delta;
        m_trimCommand.reset(new Timeline::TrimClipInCommand(
            m_model, m_markersModel, trackIndex, oldClipIndex, m_trimDelta, ripple, false));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex, m_updateCommand->position() + delta);
    } else
        return false;

    // Update duration in properties
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (info && !info->producer->get_int(kShotcutSequenceProperty))
        emit durationChanged();

    return true;
}

bool TimelineDock::isFreezeClip(int trackIndex, int clipIndex)
{
    // Patti'studio: a Freeze Frame clip (a timeremap link at speed 0).
    if (trackIndex < 0 || clipIndex < 0 || isBlank(trackIndex, clipIndex)
        || isTransition(trackIndex, clipIndex))
        return false;
    auto clip = producerForClip(trackIndex, clipIndex);
    if (!clip.is_valid())
        return false;
    Mlt::Producer parent(clip.is_cut() ? clip.parent() : clip);
    std::unique_ptr<Mlt::Link> link(MLT.getLink("timeremap", &parent));
    if (!link)
        return false;
    if (link->get_int("pattistudio:freeze"))
        return true;
    // Freeze clips made before the marker: one speed key of 0.
    const QString map = QString::fromLatin1(link->get("speed_map")).trimmed();
    return !map.isEmpty() && !map.contains(';') && map.section('=', -1).toDouble() == 0.0;
}

bool TimelineDock::trimClipOut(int trackIndex, int clipIndex, int delta, bool ripple, bool roll)
{
    emit trimStarted();
    // Patti'studio (owner report 2026-12-18): dragging a Freeze Frame longer
    // over the next clip made a crossfade into it, so the video played on.
    // A freeze clip always pushes the clips after it instead.
    if (!roll && !ripple && isFreezeClip(trackIndex, clipIndex))
        ripple = true;
    if (dynamic_cast<Timeline::RemoveTransitionByTrimOutCommand *>(m_trimCommand.get())) {
        if (delta < 0) {
            // Do not trim past the removed transition
            return false;
        } else {
            // Untrimming - Restore the transition
            dynamic_cast<Timeline::RemoveTransitionByTrimOutCommand *>(m_trimCommand.get())->undo();
            m_trimCommand.release();
            m_undoHelper.release();
            delta += m_trimDelta;
            m_trimDelta = 0;
        }
    }
    if (!ripple && !roll && m_model.addTransitionByTrimOutValid(trackIndex, clipIndex, delta)) {
        if (!Settings.timelineAllowTransitions())
            return false;
        m_model.addTransitionByTrimOut(trackIndex, clipIndex, delta);
        m_transitionDelta += delta;
        m_trimCommand.reset(new Timeline::AddTransitionByTrimOutCommand(m_model,
                                                                        trackIndex,
                                                                        clipIndex,
                                                                        m_transitionDelta,
                                                                        m_trimDelta,
                                                                        false));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex, -1);
    } else if (!ripple && !roll
               && m_model.removeTransitionByTrimOutValid(trackIndex, clipIndex, delta)) {
        Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
        std::unique_ptr<Mlt::ClipInfo> clipInfo = m_model.getClipInfo(trackIndex, clipIndex + 1);
        QString xml = MLT.XML(clipInfo->producer);
        m_model.liftClip(trackIndex, clipIndex + 1);
        if (delta < 0) {
            m_model.trimClipOut(trackIndex, clipIndex, -clipInfo->length, false, false);
            m_trimDelta += -clipInfo->length;
        } else if (delta > 0) {
            m_model.trimClipIn(trackIndex, clipIndex + 2, -clipInfo->length, false, false);
            m_transitionDelta = 0;
        }
        m_trimCommand.reset(new Timeline::RemoveTransitionByTrimOutCommand(m_model,
                                                                           trackIndex,
                                                                           clipIndex + 1,
                                                                           m_trimDelta,
                                                                           xml,
                                                                           false));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex, -1);
    } else if (!ripple && !roll && m_model.trimTransitionInValid(trackIndex, clipIndex, delta)) {
        m_model.trimTransitionIn(trackIndex, clipIndex, delta);
        m_trimDelta += delta;
        m_trimCommand.reset(new Timeline::TrimTransitionInCommand(m_model,
                                                                  trackIndex,
                                                                  clipIndex,
                                                                  m_trimDelta,
                                                                  false));
    } else if (m_model.trimClipOutValid(trackIndex, clipIndex, delta, ripple || roll)) {
        if (!m_undoHelper) {
            m_undoHelper.reset(new UndoHelper(m_model));
            if (!ripple)
                m_undoHelper->setHints(UndoHelper::SkipXML);
            m_undoHelper->recordBeforeState(
                Settings.timelineRippleAllTracks() ? QSet<int>() : QSet<int>{trackIndex});
        }
        if (roll && delta < 0 && m_model.trimClipInValid(trackIndex, clipIndex + 1, -delta, false)) {
            m_model.trimClipIn(trackIndex, clipIndex + 1, -delta, false, false);
        }
        m_model.trimClipOut(trackIndex, clipIndex, delta, ripple, Settings.timelineRippleAllTracks());
        if (roll && delta > 0 && m_model.trimClipInValid(trackIndex, clipIndex + 2, -delta, false)) {
            m_model.trimClipIn(trackIndex, clipIndex + 2, -delta, false, false);
        }

        m_trimDelta += delta;
        m_trimCommand.reset(new Timeline::TrimClipOutCommand(
            m_model, m_markersModel, trackIndex, clipIndex, m_trimDelta, ripple, false));
        if (m_updateCommand && m_updateCommand->trackIndex() == trackIndex
            && m_updateCommand->clipIndex() == clipIndex)
            m_updateCommand->setPosition(trackIndex, clipIndex, -1);
    } else
        return false;

    // Update duration in properties
    auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (info && !info->producer->get_int(kShotcutSequenceProperty))
        emit durationChanged();

    return true;
}

bool TimelineDock::resizeTransition(int trackIndex, int clipIndex, int delta)
{
    emit trimStarted();
    if (m_model.resizeTransitionValid(trackIndex, clipIndex, delta)) {
        m_model.trimTransitionIn(trackIndex, clipIndex - 1, -delta);
        m_model.trimTransitionOut(trackIndex, clipIndex + 1, -delta);
        m_trimDelta += delta;
        m_trimCommand.reset(new Timeline::ResizeTransitionCommand(m_model,
                                                                  trackIndex,
                                                                  clipIndex,
                                                                  m_trimDelta,
                                                                  false));
        return true;
    }
    return false;
}

/*!
    \qmlmethod void TimelineDock::insert(int trackIndex, int position, string xml, bool seek)
    \brief Inserts the producer described by \a xml at time \a position on \a trackIndex,
    rippling downstream clips. Pass \c -1 for \a position to use the playhead.
    If \a seek is \c true, moves the playhead to the end of the inserted clip.
*/

void TimelineDock::insert(int trackIndex, int position, const QString &xml, bool seek)
{
    // Validations
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (xml.contains(MAIN.fileName()) && MAIN.isSourceClipMyProject())
        return;

    // Use MLT XML on the clipboard if it exists and is newer than source clip.
    QString xmlToUse = QGuiApplication::clipboard()->text();
    if (isSystemClipboardValid(xmlToUse)) {
        if (!Settings.proxyEnabled()) {
            ProxyManager::filterXML(xmlToUse, "");
        }
    } else {
        xmlToUse.clear();
    }

    if (MLT.isSeekableClip() || MLT.savedProducer() || !xml.isEmpty() || !xmlToUse.isEmpty()) {
        Mlt::Producer producer;
        if (xmlToUse.isEmpty() && xml.isEmpty()) {
            Mlt::Producer producer(MLT.isClip() ? MLT.producer() : MLT.savedProducer());
            if (MLT.isLiveProducer(&producer)) {
                LongUiTask::cancel();
                DurationDialog durationDialog(this);
                durationDialog.setDuration(MLT.profile().fps() * 5);
                if (durationDialog.exec() == QDialog::Accepted) {
                    producer.set_in_and_out(0, durationDialog.duration() - 1);
                } else {
                    return;
                }
            } else {
                ProxyManager::generateIfNotExists(producer);
            }
            xmlToUse = MLT.XML(&producer);
        } else if (!xml.isEmpty()) {
            xmlToUse = xml;
        } else {
            producer = Mlt::Producer(MLT.profile(), "xml-string", xmlToUse.toUtf8().constData());
        }
        if (xmlToUse.isEmpty()) {
            return;
        }
        if (position < 0) {
            position = qMax(m_position, 0);
        }

        // Insert multiple if the XML is a <tractor> with child <property name="shotcut">1</property>
        // No need to create a track in an empty timeline.
        // This can be a macro of QUndoCommands.
        if (producer.is_valid() && producer.type() == mlt_service_tractor_type
            && producer.get_int(kShotcutXmlProperty)) {
            Mlt::Tractor tractor(producer);
            Mlt::ClipInfo info;
            MAIN.undoStack()->beginMacro(tr("Insert multiple into timeline"));
            Mlt::Controller::RefreshBlocker blocker;

            // Loop over each source track
            for (int mltTrackIndex = 0; mltTrackIndex < tractor.count(); mltTrackIndex++) {
                QScopedPointer<Mlt::Producer> srcTrack(tractor.track(mltTrackIndex));
                if (srcTrack) {
                    const auto trackIndex = currentTrack() + mltTrackIndex;
                    addTrackIfNeeded(trackIndex, srcTrack.get());
                    PendingTransitionState pendingTransition;

                    // Insert the clips for this track
                    Mlt::Playlist playlist(*srcTrack);
                    for (int mltClipIndex = 0; mltClipIndex < playlist.count(); mltClipIndex++) {
                        if (!playlist.is_blank(mltClipIndex)) {
                            playlist.clip_info(mltClipIndex, &info);
                            if (isTransitionClipboardClip(info)) {
                                beginPendingTransition(pendingTransition, info);
                                continue;
                            }
                            Mlt::Producer clip(info.producer);
                            const bool matchesPendingRight
                                = matchesPendingTransitionRight(pendingTransition, clip);
                            applyTransitionAwareInOut(clip,
                                                      info,
                                                      matchesPendingRight,
                                                      pendingTransition.rightIn);
                            // The right clip is inserted at the start of the transition,
                            // which restores the original total duration when mixed.
                            const int insertPosition = position + info.start
                                                       - (matchesPendingRight
                                                              ? pendingTransition.duration
                                                              : 0);
                            bool lastClip = mltTrackIndex == tractor.count() - 1
                                            && mltClipIndex == playlist.count() - 1;
                            MAIN.undoStack()->push(new Timeline::InsertCommand(m_model,
                                                                               m_markersModel,
                                                                               trackIndex,
                                                                               insertPosition,
                                                                               MLT.XML(&clip),
                                                                               lastClip));

                            if (pendingTransition.duration > 0) {
                                const int rightClipIndex = clipIndexAtPosition(trackIndex,
                                                                               insertPosition);
                                const int leftClipIndex = rightClipIndex - 1;
                                if (matchesPendingRight && leftClipIndex >= 0 && rightClipIndex >= 0
                                    && !isBlank(trackIndex, leftClipIndex)
                                    && !isBlank(trackIndex, rightClipIndex)
                                    && !isTransition(trackIndex, leftClipIndex)
                                    && !isTransition(trackIndex, rightClipIndex)
                                    && m_model.addTransitionByTrimOutValid(trackIndex,
                                                                           leftClipIndex,
                                                                           -pendingTransition
                                                                                .duration)) {
                                    MAIN.undoStack()->push(
                                        new Timeline::AddTransitionByTrimOutCommand(m_model,
                                                                                    trackIndex,
                                                                                    leftClipIndex,
                                                                                    -pendingTransition
                                                                                         .duration,
                                                                                    0));
                                }
                                clearPendingTransition(pendingTransition);
                            }
                        }
                    }
                }
            }
            // Restore groups: find each inserted clip by position and create GroupCommands.
            QMap<int, Timeline::GroupCommand *> groupCommands;
            QMap<int, int> groupClipCounts;
            for (int mltTrackIndex = 0; mltTrackIndex < tractor.count(); mltTrackIndex++) {
                QScopedPointer<Mlt::Producer> srcTrack(tractor.track(mltTrackIndex));
                if (srcTrack) {
                    const auto destTrackIndex = currentTrack() + mltTrackIndex;
                    Mlt::Playlist srcPlaylist(*srcTrack);
                    Mlt::ClipInfo clipInfo;
                    for (int mltClipIndex = 0; mltClipIndex < srcPlaylist.count(); mltClipIndex++) {
                        if (!srcPlaylist.is_blank(mltClipIndex)) {
                            srcPlaylist.clip_info(mltClipIndex, &clipInfo);
                            if (isTransitionClipboardClip(clipInfo))
                                continue;
                            if (clipInfo.cut
                                && clipInfo.cut->property_exists(kShotcutGroupProperty)) {
                                int group = clipInfo.cut->get_int(kShotcutGroupProperty);
                                int destClipIndex = clipIndexAtPosition(destTrackIndex,
                                                                        position + clipInfo.start);
                                if (destClipIndex >= 0 && !isBlank(destTrackIndex, destClipIndex)) {
                                    if (!groupCommands.contains(group))
                                        groupCommands[group] = new Timeline::GroupCommand(m_model);
                                    groupCommands[group]->addToGroup(destTrackIndex, destClipIndex);
                                    groupClipCounts[group]++;
                                }
                            }
                        }
                    }
                }
            }
            for (auto it = groupCommands.constBegin(); it != groupCommands.constEnd(); ++it) {
                if (groupClipCounts.value(it.key()) >= 2) {
                    MAIN.undoStack()->push(it.value());
                } else {
                    delete it.value();
                }
            }
            MAIN.undoStack()->endMacro();

        } else {
            if (m_model.trackList().size() == 0) {
                position = 0;
                if (Settings.timelineAutoAddTracks())
                    addAudioTrack();
                addVideoTrack();
            }
            MAIN.undoStack()->push(new Timeline::InsertCommand(m_model,
                                                               m_markersModel,
                                                               trackIndex,
                                                               position,
                                                               xmlToUse,
                                                               seek));
        }
        if (m_position < 0) {
            // This happens when pasting in a new session
            MAIN.openCut(new Mlt::Producer(m_model.tractor()));
        }
    } else if (!MLT.isSeekableClip()) {
        emitNonSeekableWarning();
    }
}

void TimelineDock::selectClip(int trackIndex, int clipIndex)
{
    setSelection(QList<QPoint>() << QPoint(clipIndex, trackIndex));
}

void TimelineDock::setZoomScale(double scale)
{
    const double clamped = qBound(0.01, scale, 27.01);
    if (!m_quickView.rootObject()) {
        m_model.setScaleFactor(clamped);
        return;
    }
    emit setZoom(std::pow(std::max(0.0, clamped - 0.01), 1.0 / 3.0));
}

void TimelineDock::onMultitrackClosed()
{
    stopRecording();
    m_position = -1;
    m_ignoreNextPositionChange = false;
    m_trimDelta = 0;
    m_transitionDelta = 0;
    setSelection();
    emit setZoom(1.0);
}

void TimelineDock::reloadTimelineModels()
{
    m_markersModel.load(m_model.tractor());
    m_subtitlesModel.load(m_model.tractor());
}

/*!
    \qmlmethod void TimelineDock::overwrite(int trackIndex, int position, string xml, bool seek)
    \brief Overwrites at time \a position on \a trackIndex with the producer described by \a xml.
    Pass \c -1 for \a position to use the playhead.
    If \a seek is \c true, moves the playhead to the end of the overwritten region.
*/

void TimelineDock::overwrite(int trackIndex, int position, const QString &xml, bool seek)
{
    // Validations
    if (trackIndex < 0)
        trackIndex = currentTrack();
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (xml.contains(MAIN.fileName()) && MAIN.isSourceClipMyProject())
        return;

    // Use MLT XML on the clipboard if it exists and is newer than source clip.
    QString xmlToUse = QGuiApplication::clipboard()->text();
    if (isSystemClipboardValid(xmlToUse)) {
        if (!Settings.proxyEnabled()) {
            ProxyManager::filterXML(xmlToUse, "");
        }
    } else {
        xmlToUse.clear();
    }

    if (MLT.isSeekableClip() || MLT.savedProducer() || !xml.isEmpty() || !xmlToUse.isEmpty()) {
        Mlt::Producer producer;
        if (xmlToUse.isEmpty() && xml.isEmpty()) {
            Mlt::Producer producer(MLT.isClip() ? MLT.producer() : MLT.savedProducer());
            if (MLT.isLiveProducer(&producer)) {
                LongUiTask::cancel();
                DurationDialog durationDialog(this);
                durationDialog.setDuration(MLT.profile().fps() * 5);
                if (durationDialog.exec() == QDialog::Accepted) {
                    producer.set_in_and_out(0, durationDialog.duration() - 1);
                } else {
                    return;
                }
            } else {
                ProxyManager::generateIfNotExists(producer);
            }
            xmlToUse = MLT.XML(&producer);
        } else if (!xml.isEmpty()) {
            if (MLT.isLiveProducer()) {
                LongUiTask::cancel();
                DurationDialog durationDialog(this);
                durationDialog.setDuration(MLT.profile().fps() * 5);
                if (durationDialog.exec() == QDialog::Accepted) {
                    MLT.producer()->set_in_and_out(0, durationDialog.duration() - 1);
                    xmlToUse = MLT.XML();
                } else {
                    xmlToUse = xml;
                }
            } else {
                xmlToUse = xml;
            }
        } else {
            producer = Mlt::Producer(MLT.profile(), "xml-string", xmlToUse.toUtf8().constData());
        }
        if (position < 0) {
            position = qMax(m_position, 0);
        }

        // Overwrite multiple if the XML is a <tractor> with child <property name="shotcut">1</property>
        // No need to create a track in an empty timeline.
        // This can be a macro of QUndoCommands.
        if (producer.is_valid() && producer.type() == mlt_service_tractor_type
            && producer.get_int(kShotcutXmlProperty)) {
            Mlt::Tractor tractor(producer);
            Mlt::ClipInfo info;
            MAIN.undoStack()->beginMacro(tr("Overwrite multiple onto timeline"));
            Mlt::Controller::RefreshBlocker blocker;

            // Loop over each source track
            for (int mltTrackIndex = 0; mltTrackIndex < tractor.count(); mltTrackIndex++) {
                QScopedPointer<Mlt::Producer> srcTrack(tractor.track(mltTrackIndex));
                if (srcTrack) {
                    const auto trackIndex = currentTrack() + mltTrackIndex;
                    addTrackIfNeeded(trackIndex, srcTrack.get());
                    PendingTransitionState pendingTransition;

                    // Insert the clips for this track
                    Mlt::Playlist playlist(*srcTrack);
                    for (int mltClipIndex = 0; mltClipIndex < playlist.count(); mltClipIndex++) {
                        if (!playlist.is_blank(mltClipIndex)) {
                            playlist.clip_info(mltClipIndex, &info);
                            if (isTransitionClipboardClip(info)) {
                                beginPendingTransition(pendingTransition, info);
                                continue;
                            }
                            Mlt::Producer clip(info.producer);
                            const bool matchesPendingRight
                                = matchesPendingTransitionRight(pendingTransition, clip);
                            applyTransitionAwareInOut(clip,
                                                      info,
                                                      matchesPendingRight,
                                                      pendingTransition.rightIn);
                            // The right clip is overwritten at the start of the transition,
                            // which restores the original total duration when mixed.
                            const int overwritePosition = position + info.start
                                                          - (matchesPendingRight
                                                                 ? pendingTransition.duration
                                                                 : 0);
                            MAIN.undoStack()->push(new Timeline::OverwriteCommand(m_model,
                                                                                  trackIndex,
                                                                                  overwritePosition,
                                                                                  MLT.XML(&clip),
                                                                                  false));

                            if (pendingTransition.duration > 0) {
                                const int rightClipIndex = clipIndexAtPosition(trackIndex,
                                                                               overwritePosition);
                                const int leftClipIndex = rightClipIndex - 1;
                                if (matchesPendingRight && leftClipIndex >= 0 && rightClipIndex >= 0
                                    && !isBlank(trackIndex, leftClipIndex)
                                    && !isBlank(trackIndex, rightClipIndex)
                                    && !isTransition(trackIndex, leftClipIndex)
                                    && !isTransition(trackIndex, rightClipIndex)
                                    && m_model.addTransitionByTrimOutValid(trackIndex,
                                                                           leftClipIndex,
                                                                           -pendingTransition
                                                                                .duration)) {
                                    MAIN.undoStack()->push(
                                        new Timeline::AddTransitionByTrimOutCommand(m_model,
                                                                                    trackIndex,
                                                                                    leftClipIndex,
                                                                                    -pendingTransition
                                                                                         .duration,
                                                                                    0));
                                }
                                clearPendingTransition(pendingTransition);
                            }
                        }
                    }
                }
            }
            // Restore groups: find each overwritten clip by position and create GroupCommands.
            QMap<int, Timeline::GroupCommand *> groupCommands;
            QMap<int, int> groupClipCounts;
            for (int mltTrackIndex = 0; mltTrackIndex < tractor.count(); mltTrackIndex++) {
                QScopedPointer<Mlt::Producer> srcTrack(tractor.track(mltTrackIndex));
                if (srcTrack) {
                    const auto destTrackIndex = currentTrack() + mltTrackIndex;
                    Mlt::Playlist srcPlaylist(*srcTrack);
                    Mlt::ClipInfo clipInfo;
                    for (int mltClipIndex = 0; mltClipIndex < srcPlaylist.count(); mltClipIndex++) {
                        if (!srcPlaylist.is_blank(mltClipIndex)) {
                            srcPlaylist.clip_info(mltClipIndex, &clipInfo);
                            if (isTransitionClipboardClip(clipInfo))
                                continue;
                            if (clipInfo.cut
                                && clipInfo.cut->property_exists(kShotcutGroupProperty)) {
                                int group = clipInfo.cut->get_int(kShotcutGroupProperty);
                                int destClipIndex = clipIndexAtPosition(destTrackIndex,
                                                                        position + clipInfo.start);
                                if (destClipIndex >= 0 && !isBlank(destTrackIndex, destClipIndex)) {
                                    if (!groupCommands.contains(group))
                                        groupCommands[group] = new Timeline::GroupCommand(m_model);
                                    groupCommands[group]->addToGroup(destTrackIndex, destClipIndex);
                                    groupClipCounts[group]++;
                                }
                            }
                        }
                    }
                }
            }
            for (auto it = groupCommands.constBegin(); it != groupCommands.constEnd(); ++it) {
                if (groupClipCounts.value(it.key()) >= 2) {
                    MAIN.undoStack()->push(it.value());
                } else {
                    delete it.value();
                }
            }
            MAIN.undoStack()->endMacro();

        } else {
            if (m_model.trackList().size() == 0) {
                position = 0;
                if (Settings.timelineAutoAddTracks())
                    addAudioTrack();
                addVideoTrack();
            }
            MAIN.undoStack()->push(
                new Timeline::OverwriteCommand(m_model, trackIndex, position, xmlToUse, seek));
        }
        if (m_position < 0) {
            // This happens when pasting in a new session
            MAIN.openCut(new Mlt::Producer(m_model.tractor()));
        }
    } else if (!MLT.isSeekableClip()) {
        emitNonSeekableWarning();
    }
}

void TimelineDock::appendFromPlaylist(Mlt::Playlist *playlist, bool skipProxy, bool emptyTrack)
{
    int trackIndex = currentTrack();
    if (trackIndex >= 0 && emptyTrack) {
        if (trackIndex < m_model.trackList().size()) {
            int i = m_model.trackList().at(trackIndex).mlt_index;
            QScopedPointer<Mlt::Producer> producer(m_model.tractor()->track(i));
            if (producer) {
                Mlt::Playlist track(*producer);
                if (!isEmptyTrack(track)) {
                    trackIndex = addVideoTrack();
                }
            }
        }
    }
    if (trackIndex < 0) {
        trackIndex = 0;
    }

    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    // Workaround a bug with first slide of slideshow animation not working.
    if (skipProxy) {
        // Initialize the multitrack with a bogus clip and remove it.
        Mlt::Producer producer(playlist->get_clip(0));
        auto clipIndex = m_model.appendClip(trackIndex, producer);
        if (clipIndex >= 0)
            m_model.removeClip(trackIndex, clipIndex, false);
    }
    disconnect(&m_model, &MultitrackModel::appended, this, &TimelineDock::selectClip);
    auto autoAddTracks = Settings.timelineAutoAddTracks();
    auto emptyTimeline = m_model.trackList().size() == 0;
    Settings.setTimelineAutoAddTracks(false);
    MAIN.undoStack()->push(
        new Timeline::AppendCommand(m_model, trackIndex, MLT.XML(playlist), skipProxy));
    connect(&m_model,
            &MultitrackModel::appended,
            this,
            &TimelineDock::selectClip,
            Qt::QueuedConnection);
    Settings.setTimelineAutoAddTracks(autoAddTracks);
    if (autoAddTracks && emptyTimeline)
        addAudioTrack();
    m_model.checkForEmptyTracks(trackIndex);
}

/*!
    \qmlmethod bool TimelineDock::changeGain(int trackIndex, int clipIndex, double gain)
    \brief Sets the audio \a gain of the clip at (\a trackIndex, \a clipIndex).
    Returns \c true on success.
*/

bool TimelineDock::changeGain(int trackIndex, int clipIndex, double gain)
{
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return false;
    }
    Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);

    // ignore request and return false if there are keyframes
    auto producer = producerForClip(trackIndex, clipIndex);
    std::unique_ptr<Mlt::Filter> filter(MLT.getFilter("audioGain", &producer));
    if (filter && filter->is_valid()) {
        Mlt::Animation anim = filter->get_animation("level");
        if (anim.is_valid() && anim.key_count() > 1)
            return false;
    }

    MAIN.undoStack()->push(new Timeline::ChangeGainCommand(m_model, trackIndex, clipIndex, gain));
    emit gainChanged(gain);
    return true;
}

/*!
    \qmlmethod void TimelineDock::fadeIn(int trackIndex, int clipIndex, int duration)
    \brief Sets the fade-in \a duration (frames) for the clip at (\a trackIndex, \a clipIndex).
    Pass \c -1 for \a clipIndex to use the clip under the playhead.
*/

void TimelineDock::fadeIn(int trackIndex, int clipIndex, int duration)
{
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (duration < 0)
        return;
    Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
    MAIN.undoStack()->push(new Timeline::FadeInCommand(m_model, trackIndex, clipIndex, duration));
    emit fadeInChanged(duration);
}

/*!
    \qmlmethod void TimelineDock::fadeOut(int trackIndex, int clipIndex, int duration)
    \brief Sets the fade-out \a duration (frames) for the clip at (\a trackIndex, \a clipIndex).
    Pass \c -1 for \a clipIndex to use the clip under the playhead.
*/

void TimelineDock::fadeOut(int trackIndex, int clipIndex, int duration)
{
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    if (duration < 0)
        return;
    Q_ASSERT(trackIndex >= 0 && clipIndex >= 0);
    MAIN.undoStack()->push(new Timeline::FadeOutCommand(m_model, trackIndex, clipIndex, duration));
    emit fadeOutChanged(duration);
}

/*!
    \qmlmethod void TimelineDock::seekPreviousEdit()
    \brief Seeks the playhead to the nearest edit point (clip boundary) before the current position.
*/

void TimelineDock::seekPreviousEdit()
{
    if (!MLT.isMultitrack())
        return;
    if (!m_model.tractor())
        return;

    int newPosition = -1;
    int n = m_model.tractor()->count();
    for (int i = 0; i < n; i++) {
        QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
        if (track) {
            Mlt::Playlist playlist(*track);
            // Skip empty tracks (tracks with only one blank clip)
            if (isEmptyTrack(playlist))
                continue;
            int clipIndex = playlist.get_clip_index_at(m_position);
            if (clipIndex >= 0 && m_position == playlist.clip_start(clipIndex))
                --clipIndex;
            if (clipIndex >= 0)
                newPosition = qMax(newPosition, playlist.clip_start(clipIndex));
        }
    }
    if (newPosition != m_position)
        setPosition(newPosition);
}

/*!
    \qmlmethod void TimelineDock::seekNextEdit()
    \brief Seeks the playhead to the nearest edit point (clip boundary) after the current position.
*/

void TimelineDock::seekNextEdit()
{
    if (!MLT.isMultitrack())
        return;
    if (!m_model.tractor())
        return;

    int newPosition = std::numeric_limits<int>::max();
    int n = m_model.tractor()->count();
    for (int i = 0; i < n; i++) {
        QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(i));
        if (track) {
            Mlt::Playlist playlist(*track);
            // Skip empty tracks (tracks with only one blank clip)
            if (isEmptyTrack(playlist))
                continue;
            int clipIndex = playlist.get_clip_index_at(m_position) + 1;
            if (clipIndex < playlist.count())
                newPosition = qMin(newPosition, playlist.clip_start(clipIndex));
            else if (clipIndex == playlist.count())
                newPosition = qMin(newPosition,
                                   playlist.clip_start(clipIndex) + playlist.clip_length(clipIndex));
        }
    }
    if (newPosition != m_position)
        setPosition(newPosition);
}

/*!
    \qmlmethod void TimelineDock::seekInPoint(int clipIndex)
    \brief Seeks the playhead to the in-point of the clip at \a clipIndex on the current track.
*/

void TimelineDock::seekInPoint(int clipIndex)
{
    if (!MLT.isMultitrack())
        return;
    if (!m_model.tractor())
        return;
    if (clipIndex < 0)
        return;

    int mltTrackIndex = m_model.trackList().at(currentTrack()).mlt_index;
    QScopedPointer<Mlt::Producer> track(m_model.tractor()->track(mltTrackIndex));
    if (track) {
        Mlt::Playlist playlist(*track);
        if (m_position != playlist.clip_start(clipIndex))
            setPosition(playlist.clip_start(clipIndex));
    }
}

void TimelineDock::dragEnterEvent(QDragEnterEvent *event)
{
    LOG_DEBUG() << event->mimeData()->hasFormat(Mlt::XmlMimeType);
    if (event->mimeData()->hasFormat(Mlt::XmlMimeType)) {
        MLT.pause();
        event->acceptProposedAction();
    }
}

void TimelineDock::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(Mlt::XmlMimeType)) {
        emit dragging(m_quickView.mapFromGlobal(mapToGlobal(event->position())),
                      event->mimeData()->text().toInt());
        event->acceptProposedAction();
    }
}

void TimelineDock::dragLeaveEvent(QDragLeaveEvent *event)
{
    Q_UNUSED(event);
    emit dropped();
}

void TimelineDock::dropEvent(QDropEvent *event)
{
    if (event->mimeData()->hasFormat(Mlt::XmlMimeType)) {
        emit dragging(m_quickView.mapFromGlobal(mapToGlobal(event->position())),
                      event->mimeData()->text().toInt());
        int trackIndex = currentTrack();
        if (trackIndex >= 0) {
            emit dropAccepted(QString::fromUtf8(event->mimeData()->data(Mlt::XmlMimeType)));
            event->acceptProposedAction();
        }
    }
    emit dropped();
}

bool TimelineDock::event(QEvent *event)
{
    bool result = QDockWidget::event(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange)
        load(true);
    return result;
}

void TimelineDock::keyPressEvent(QKeyEvent *event)
{
    QDockWidget::keyPressEvent(event);
    if (!event->isAccepted())
        MAIN.keyPressEvent(event);
}

void TimelineDock::keyReleaseEvent(QKeyEvent *event)
{
    QDockWidget::keyReleaseEvent(event);
    if (!event->isAccepted())
        MAIN.keyReleaseEvent(event);
}

void TimelineDock::load(bool force)
{
    if (m_quickView.source().isEmpty() || force) {
        int saveCurrentTrack = -1;
        if (!m_quickView.source().isEmpty())
            saveCurrentTrack = currentTrack();
        QDir sourcePath = QmlUtilities::qmlDir();
        sourcePath.cd("views");
        sourcePath.cd("timeline");
        m_quickView.setFocusPolicy(isFloating() ? Qt::NoFocus : Qt::StrongFocus);
        m_quickView.setSource(QUrl::fromLocalFile(sourcePath.filePath("timeline.qml")));
        if (force && Settings.timelineShowWaveforms())
            m_model.reload();
        if (saveCurrentTrack != -1)
            setCurrentTrack(saveCurrentTrack);
    } else if (Settings.timelineShowWaveforms()) {
        m_model.reload();
    }
}

void TimelineDock::onTopLevelChanged(bool floating)
{
    m_quickView.setFocusPolicy(floating ? Qt::NoFocus : Qt::StrongFocus);
}

void TimelineDock::onTransitionAdded(int trackIndex, int clipIndex, int position, bool ripple)
{
    setSelection(); // cleared
    Timeline::AddTransitionCommand *command
        = new Timeline::AddTransitionCommand(*this, trackIndex, clipIndex, position, ripple);
    MAIN.undoStack()->push(command);
    // Select the transition.
    setSelection(QList<QPoint>() << QPoint(command->getTransitionIndex(), trackIndex));
}

void TimelineDock::onTimelineRightClicked()
{
    m_mainMenu->popup(QCursor::pos());
}

void TimelineDock::onClipRightClicked()
{
    bool card = false;
    bool board = false;
    if (!m_selection.selectedClips.isEmpty()) {
        const QPoint selected = m_selection.selectedClips.first();
        card = isStatCard(selected.y(), selected.x());
        if (card) {
            auto producer = producerForClip(selected.y(), selected.x());
            StatCard::Card settings;
            board = StatCardClip::readSettings(producer, &settings) && settings.kind == "scoreboard";
        }
    }
    Actions["timelineEditStatCardAction"]->setText(board ? tr("Edit Scoreboard at Playhead...")
                                                        : tr("Edit Stat Card..."));
    Actions["timelineEditStatCardAction"]->setVisible(card);
    m_scoreLeft->setVisible(board);
    m_scoreRight->setVisible(board);
    m_clipMenu->popup(QCursor::pos());
}

void TimelineDock::onNoMoreEmptyTracks(bool isAudio)
{
    if (Settings.timelineAutoAddTracks()) {
        if (isAudio) {
            addAudioTrack();
        } else {
            addVideoTrack();
            incrementCurrentTrack(1);
        }
    }
}

void TimelineDock::addGenerator(QWidget *widget)
{
    auto dialog = new QDialog(this);
    dialog->resize(426, 288);
    dialog->setWindowModality(QmlApplication::dialogModality());
    auto vlayout = new QVBoxLayout(dialog);
    vlayout->addWidget(widget);
    auto buttonBox = new QDialogButtonBox(dialog);
    buttonBox->setOrientation(Qt::Horizontal);
    buttonBox->setStandardButtons(QDialogButtonBox::Cancel | QDialogButtonBox::Ok);
    vlayout->addWidget(buttonBox);
    connect(buttonBox, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    connect(dialog, &QDialog::finished, this, [=](int result) {
        if (QDialog::Rejected == result)
            return;
        const auto name = widget->objectName();
        auto dialog = dynamic_cast<AbstractProducerWidget *>(widget);
        if (QLatin1String("GlaxnimateProducerWidget") == name) {
            auto glax = qobject_cast<GlaxnimateProducerWidget *>(widget);
            glax->setLaunchOnNew(false);
        }

        auto &profile = MLT.profile();
        auto producer = dialog->newProducer(profile);
        if (!(producer && producer->is_valid())) {
            delete producer;
            return;
        }
        if (!profile.is_explicit()) {
            profile.from_producer(*producer);
            profile.set_width(Util::coerceMultiple(profile.width()));
            profile.set_height(Util::coerceMultiple(profile.height()));
        }
        MLT.updatePreviewProfile();
        MLT.setPreviewScale(Settings.playerPreviewScale());
        if (QDialog::Accepted == result) {
            auto trackType = (QLatin1String("ToneProducerWidget") == name) ? AudioTrackType
                                                                           : VideoTrackType;
            auto trackIndex = addTrackIfNeeded(trackType);
            overwrite(trackIndex, -1, MLT.XML(producer), false);
            delete producer;
        }
        if (QLatin1String("TextProducerWidget") == name) {
            MAIN.onFiltersDockTriggered();
        } else {
            MAIN.onPropertiesDockTriggered();
        }
    });
    if (QLatin1String("NoiseWidget") == widget->objectName()) {
        emit dialog->finished(QDialog::Accepted);
    } else {
        dialog->show();
    }
}

void TimelineDock::addGenerator()
{
    if (sender()->objectName() == "color")
        addGenerator(new ColorProducerWidget(this));
    else if (sender()->objectName() == "text")
        addGenerator(new TextProducerWidget(this));
    else if (sender()->objectName() == "glaxnimate")
        addGenerator(new GlaxnimateProducerWidget(this));
    else if (sender()->objectName() == "noise")
        addGenerator(new NoiseWidget(this));
    else if (sender()->objectName() == "test_pat_B")
        addGenerator(new ColorBarsWidget(this));
    else if (sender()->objectName() == "tone")
        addGenerator(new ToneProducerWidget(this));
    else if (sender()->objectName() == "count")
        addGenerator(new CountProducerWidget(this));
    else if (sender()->objectName() == "blipflash")
        addGenerator(new BlipProducerWidget(this));
    else if (sender()->objectName() == "adjustment")
        addAdjustmentClip();
}

void TimelineDock::addAdjustmentClip()
{
    auto &profile = MLT.profile();
    Mlt::Producer producer(profile, "color:0");
    if (!producer.is_valid())
        return;
    producer.set("mlt_image_format", "rgba");
    producer.set("meta.fx_cut", 1);
    // Give the dummy clip the profile's media size: filters applied to an
    // adjustment clip (e.g. Size, Position & Rotate / affine) read
    // meta.media.width/height from the frame to compute their geometry.
    // Without them the affine transition gets 0x0 and paints a black mask
    // over the clips below.
    producer.set("meta.media.width", profile.width());
    producer.set("meta.media.height", profile.height());
    producer.set(kShotcutProducerProperty, "adjustment");
    producer.set(kShotcutCaptionProperty, tr("Adjustment Clip").toUtf8().constData());
    MLT.setDurationFromDefault(&producer);
    auto trackIndex = addTrackIfNeeded(VideoTrackType);
    overwrite(trackIndex, -1, MLT.XML(&producer), false);
}

class FindProducersByHashParser : public Mlt::Parser
{
private:
    QString m_hash;
    QList<Mlt::Producer> m_producers;

public:
    FindProducersByHashParser(const QString &hash)
        : Mlt::Parser()
        , m_hash(hash)
    {}

    QList<Mlt::Producer> &producers() { return m_producers; }

    int on_start_filter(Mlt::Filter *) { return 0; }
    int on_start_producer(Mlt::Producer *producer)
    {
        if (producer->is_cut() && Util::getHash(producer->parent()) == m_hash)
            m_producers << Mlt::Producer(producer);
        return 0;
    }
    int on_end_producer(Mlt::Producer *) { return 0; }
    int on_start_playlist(Mlt::Playlist *) { return 0; }
    int on_end_playlist(Mlt::Playlist *) { return 0; }
    int on_start_tractor(Mlt::Tractor *) { return 0; }
    int on_end_tractor(Mlt::Tractor *) { return 0; }
    int on_start_multitrack(Mlt::Multitrack *) { return 0; }
    int on_end_multitrack(Mlt::Multitrack *) { return 0; }
    int on_start_track() { return 0; }
    int on_end_track() { return 0; }
    int on_end_filter(Mlt::Filter *) { return 0; }
    int on_start_transition(Mlt::Transition *) { return 0; }
    int on_end_transition(Mlt::Transition *) { return 0; }
    int on_start_chain(Mlt::Chain *) { return 0; }
    int on_end_chain(Mlt::Chain *) { return 0; }
    int on_start_link(Mlt::Link *) { return 0; }
    int on_end_link(Mlt::Link *) { return 0; }
};

void TimelineDock::replaceClipsWithHash(const QString &hash, Mlt::Producer &producer)
{
    FindProducersByHashParser parser(hash);
    parser.start(*model()->tractor());
    auto n = parser.producers().size();
    if (n > 1)
        MAIN.undoStack()->beginMacro(tr("Replace %n timeline clips", nullptr, n));
    for (auto &clip : parser.producers()) {
        int trackIndex = -1;
        int clipIndex = -1;
        // lookup the current track and clip index by UUID
        auto info = m_model.findClipByUuid(QUuid::fromString(clip.parent().get(kUuidProperty)),
                                           trackIndex,
                                           clipIndex);

        if (info && info->producer->is_valid() && trackIndex >= 0 && clipIndex >= 0
            && info->producer->type() != mlt_service_tractor_type) {
            if (producer.get_int(kIsProxyProperty) && info->producer->get_int(kIsProxyProperty)) {
                // Patti'studio: never make a proxy path the original export source.
                const auto original = producer.get(kOriginalResourceProperty);
                if (original && *original)
                    info->producer->set(kOriginalResourceProperty, original);
                auto caption = Util::baseName(ProxyManager::resource(*info->producer), true);
                if (!::qstrcmp(info->producer->get("mlt_service"), "timewarp")) {
                    caption
                        = QStringLiteral("%1 (%2x)").arg(caption, info->producer->get("warp_speed"));
                }
                info->producer->set(kShotcutCaptionProperty, caption.toUtf8().constData());
            } else {
                int in = clip.get_in();
                int out = clip.get_out();

                // Factor in a transition left of the clip.
                auto info2 = m_model.getClipInfo(trackIndex, clipIndex - 1);
                if (info2 && info2->producer && info2->producer->is_valid()
                    && info2->producer->get(kShotcutTransitionProperty)) {
                    in -= info2->frame_count;
                }
                // Factor in a transition right of the clip.
                info2 = m_model.getClipInfo(trackIndex, clipIndex + 1);
                if (info2 && info2->producer && info2->producer->is_valid()
                    && info2->producer->get(kShotcutTransitionProperty)) {
                    out += info2->frame_count;
                }
                Util::applyCustomProperties(producer, *info->producer, in, out);

                replace(trackIndex, clipIndex, MLT.XML(&producer));
            }
        }
    }
    if (n > 1)
        MAIN.undoStack()->endMacro();
}

/*!
    \qmlmethod void TimelineDock::recordAudio()
    \brief Starts audio recording into the current track at the playhead position.
*/

void TimelineDock::recordAudio()
{
    // Get the file name.
    auto filename = QmlApplication::getNextProjectFile("voiceover-.flac");
    if (filename.isEmpty()) {
        QString path = Settings.savePath();
        path.append("/%1.flac");
        path = path.arg(tr("voiceover"));
        auto nameFilter = QStringLiteral("FLAC (*.flac);;") + tr("All Files (*)");
        filename = QFileDialog::getSaveFileName(this,
                                                tr("Record Audio"),
                                                path,
                                                nameFilter,
                                                nullptr,
                                                Util::getFileDialogOptions());
    }
    if (filename.isEmpty()) {
        return;
    }
    if (!filename.endsWith(".flac")) {
        filename += ".flac";
    }
    auto info = QFileInfo(filename);
    Settings.setSavePath(info.path());
    MAIN.undoStack()->beginMacro(tr("Record Audio: %1").arg(info.fileName()));

    // Add renamed color clip to audio track.
    auto trackIndex = addTrackIfNeeded(AudioTrackType);
    auto clip = Mlt::Producer(MLT.profile(), "color:");
    clip.set(kShotcutCaptionProperty, info.fileName().toUtf8().constData());
    clip.set(kShotcutDetailProperty, filename.toUtf8().constData());
    clip.set(kBackgroundCaptureProperty, 1);
    clip.set("length", std::numeric_limits<int>::max());
    clip.set_in_and_out(0, 0);
    overwrite(trackIndex, -1, MLT.XML(&clip), false);
    m_recordingTrackIndex = trackIndex;
    m_recordingClipIndex = clipIndexAtPosition(trackIndex, position());

    // Start ffmpeg background job.
#if defined(Q_OS_MAC)
    QStringList args{"avformat:avfoundation:none:" + Settings.audioInput()};
    args << "-consumer"
         << "avformat:" + filename << "video_off=1"
         << "strict=-2";
    m_recordJob.reset(
        new MeltJob("vo", args, MLT.profile().frame_rate_num(), MLT.profile().frame_rate_den()));
#else
#if defined(Q_OS_WIN)
    QStringList args{"-f", "dshow", "-i", "audio=" + Settings.audioInput()};
#else
    QStringList args{"-f", "pulse", "-name", "Shotcut", "-i", Settings.audioInput()};
#endif
    args << "-flush_packets"
         << "1"
         << "-y" << filename;
    m_recordJob.reset(new FfmpegJob("vo", args, false, QThread::HighPriority));
#endif
    m_recordJob->setTarget(filename);
    connect(m_recordJob.get(), SIGNAL(started()), SLOT(onRecordStarted()));
    connect(m_recordJob.get(),
            SIGNAL(finished(AbstractJob *, bool)),
            SLOT(onRecordFinished(AbstractJob *, bool)));
    m_recordJob->start();
    m_isRecording = true;
    emit isRecordingChanged(m_isRecording);
}

void TimelineDock::onRecordStarted()
{
    // Use a timer to increase length of color clip.
    m_recordingTimer.setInterval(kRecordingTimerIntervalMs);
    connect(&m_recordingTimer, SIGNAL(timeout()), this, SLOT(updateRecording()));
    m_recordingTime = QDateTime::currentDateTime();
    m_recordingTimer.start();

    // Start playback.
    MLT.play();
}

void TimelineDock::updateRecording()
{
    const auto seconds = m_recordingTime.secsTo(QDateTime::currentDateTime());
    const auto out = qRound(MLT.profile().fps() * seconds);
    const auto info = m_model.getClipInfo(m_recordingTrackIndex, m_recordingClipIndex);
    if (info) {
        auto delta = info->frame_out - out;
        if (delta < 0) {
            m_model.trimClipOut(m_recordingTrackIndex, m_recordingClipIndex, delta, false, false);
        }
    }
    if (seconds % 3 == 1) {
        MAIN.showStatusMessage(tr("Audio Recording In Progress"), 2);
    }
}

void TimelineDock::onRecordFinished(AbstractJob *, bool success)
{
    if (!success) {
        stopRecording();
#if defined(Q_OS_UNIX) && !defined(Q_OS_MAC)
        Settings.setAudioInput(QString()); // saved input likely no longer valid
        emit showStatusMessage(tr("Record Audio error: check PulseAudio settings"));
#elif !defined(Q_OS_MAC)
        Settings.setAudioInput(QString()); // saved input likely no longer valid
        emit showStatusMessage(
            tr("Record Audio error: choose File > Open Other > Audio/Video Device"));
#endif
    }
}

/*!
    \qmlmethod void TimelineDock::stopRecording()
    \brief Stops an in-progress audio recording.
*/

void TimelineDock::stopRecording()
{
    m_recordingTimer.stop();

    if (m_isRecording) {
        m_isRecording = false;
        emit isRecordingChanged(m_isRecording);

        // Stop ffmpeg job.
        if (m_recordJob && m_recordJob->state() != QProcess::NotRunning) {
            m_recordJob->stop();

            // Stop playback.
            MLT.pause();

            // Wait for ffmpeg to flush the recording.
            LongUiTask longTask(tr("Record Audio"));
            longTask.setMinimumDuration(500);
            QFuture<int> future = QtConcurrent::run([]() {
                QThread::msleep(3000);
                return 0;
            });
            longTask.wait<int>(tr("Saving audio recording..."), future);
        }

        // Replace color clip.
        auto info = m_model.getClipInfo(m_recordingTrackIndex, m_recordingClipIndex);
        if (info && info->producer && info->producer->is_valid()) {
            Mlt::Producer clip(MLT.profile(), info->producer->get(kShotcutDetailProperty));
            lift(m_recordingTrackIndex, m_recordingClipIndex, true);
            if (clip.is_valid()) {
                overwrite(m_recordingTrackIndex, info->start, MLT.XML(&clip), false);
            }
        }
        MAIN.undoStack()->endMacro();
    }
}

// Patti'studio: stat cards and clipping a layer to one.

namespace {

// Adds or removes the mask that shows a track only inside a stat card panel.
class StatCardMaskCommand : public QUndoCommand
{
public:
    StatCardMaskCommand(MultitrackModel &model,
                        int trackIndex,
                        const QString &mask,
                        const QString &cardJson,
                        bool add)
        : m_model(model)
        , m_trackIndex(trackIndex)
        , m_mask(mask)
        , m_cardJson(cardJson)
        , m_add(add)
    {
        setText(QObject::tr("Clip layer to stat card"));
    }
    void redo() override { m_add ? attach() : detach(); }
    void undo() override { m_add ? detach() : attach(); }

private:
    Mlt::Producer *track() const
    {
        if (m_trackIndex < 0 || m_trackIndex >= m_model.trackList().size() || !m_model.tractor())
            return nullptr;
        return m_model.tractor()->track(m_model.trackList().at(m_trackIndex).mlt_index);
    }
    void attach()
    {
        std::unique_ptr<Mlt::Producer> producer(track());
        if (!producer || !producer->is_valid())
            return;
        Mlt::Filter filter(MLT.profile(), "shape");
        filter.set("resource", m_mask.toUtf8().constData());
        filter.set("use_luminance", 0); // the mask's alpha
        filter.set("use_mix", 0);
        filter.set("mix", 100);
        filter.set("softness", 0);
        filter.set("invert", 0);
        filter.set("audio_match", 0);
        filter.set("alpha_operation", "overwrite");
        filter.set(kStatCardMaskProperty, 1);
        // Hidden in Filters; the card settings let a project opened on
        // another computer draw the mask again.
        filter.set(kShotcutHiddenProperty, 1);
        filter.set(StatCardClip::kProperty, m_cardJson.toUtf8().constData());
        producer->attach(filter);
        m_model.filterAddedOrRemoved(producer.get());
        MLT.refreshConsumer();
    }
    void detach()
    {
        std::unique_ptr<Mlt::Producer> producer(track());
        if (!producer || !producer->is_valid())
            return;
        for (int i = producer->filter_count() - 1; i >= 0; --i) {
            std::unique_ptr<Mlt::Filter> filter(producer->filter(i));
            if (filter && filter->is_valid() && filter->get_int(kStatCardMaskProperty)) {
                if (m_mask.isEmpty())
                    m_mask = QString::fromUtf8(filter->get("resource"));
                if (m_cardJson.isEmpty())
                    m_cardJson = QString::fromUtf8(filter->get(StatCardClip::kProperty));
                producer->detach(*filter);
            }
        }
        m_model.filterAddedOrRemoved(producer.get());
        MLT.refreshConsumer();
    }

public:
    static constexpr const char *kStatCardMaskProperty = "pattistudio:statcardmask";

private:
    MultitrackModel &m_model;
    int m_trackIndex;
    QString m_mask;
    QString m_cardJson;
    bool m_add;
};

} // namespace

bool TimelineDock::isStatCard(int trackIndex, int clipIndex)
{
    if (trackIndex < 0 || trackIndex >= m_model.trackList().size() || clipIndex < 0
        || clipIndex >= clipCount(trackIndex) || isBlank(trackIndex, clipIndex)
        || isTransition(trackIndex, clipIndex))
        return false;
    Mlt::Producer producer = producerForClip(trackIndex, clipIndex);
    return StatCardClip::isCard(producer);
}

// Patti'studio: the background mask is attached to the entire track.
bool TimelineDock::canShareCardMask(int trackIndex, int clipIndex, const StatCard::Card &settings)
{
    const QSize size(MLT.profile().width(), MLT.profile().height());
    for (int i = 0; i < clipCount(trackIndex); ++i) {
        if (i == clipIndex || !isStatCard(trackIndex, i))
            continue;
        Mlt::Producer producer = producerForClip(trackIndex, i);
        StatCard::Card other;
        if (!StatCardClip::readSettings(producer, &other)
            || !StatCard::samePanelMask(settings, other, size)) {
            emit showStatusMessage(tr("A clipped background uses one mask per track. "
                                      "Put cards with different panel shapes on separate tracks."));
            return false;
        }
    }
    return true;
}

// Each kind of card remembers the last one made, so a series keeps its look.
static QString lastCardKey(const QString &kind)
{
    return kind.isEmpty() || kind == "stats" ? QStringLiteral("statCard/last")
                                             : QStringLiteral("statCard/last-") + kind;
}

void TimelineDock::addStatCard(const QString &theme, const QString &kind)
{
    if (!isMultitrackValid()) {
        emit showStatusMessage(tr("Open the timeline to add a stat card."));
        return;
    }
    // Start from the last card made, so a series keeps its look.
    StatCard::Card settings = StatCard::Card::defaultsFor(kind.isEmpty() ? QStringLiteral("stats")
                                                                         : kind);
    const QByteArray last = QSettings().value(lastCardKey(kind)).toByteArray();
    if (!last.isEmpty()) {
        const auto doc = QJsonDocument::fromJson(last);
        if (doc.isObject())
            settings = StatCard::Card::fromJson(doc.object());
    }
    settings.panelFill = true;
    if (kind == "scoreboard") {
        // A new match inherits the look and icons, never the previous game's kills.
        settings.insetX = settings.insetY = 0;
        settings.position = "right";
        settings.scores.clear();
        settings.setScore(0, {0, 0});
        const int remaining = m_model.tractor()->get_length() - m_position;
        if (remaining > 1)
            settings.durationSeconds = qBound(1.0, remaining / MLT.profile().fps(), 7200.0);
    }
    if (last.isEmpty() && settings.kind == "stats"
        && (theme == "prism" || theme == "circuit" || theme == "clean" || theme == "cinema"
            || theme == "pop" || theme.isEmpty())) {
        settings.showValue = true;
        settings.valueMax = 10;
        settings.labelStyle.align = "left";
        if (theme.isEmpty())
            StatCard::applyTheme(settings, "prism");
    }
    if (!theme.isEmpty())
        StatCard::applyTheme(settings, theme); // keeps the title and stats
    StatCardDialog dialog(settings, false, &MAIN);
    if (dialog.exec() != QDialog::Accepted)
        return;
    settings = dialog.settings();
    QSettings().setValue(lastCardKey(settings.kind),
                         QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact));
    const int frames = qMax(1, qRound(settings.durationSeconds * MLT.profile().fps()));
    const QString xml = StatCardClip::producerXml(settings, frames, &MAIN);
    if (xml.isEmpty()) {
        if (kind == "scoreboard")
            emit showStatusMessage(tr("Could not create the scoreboard. Check the render cache and free disk space."));
        return;
    }
    int track = -1;
    if (!addOverlayAt(xml, m_position, 0, &track))
        return;
    // Patti'studio: a Size, Position & Rotate on the card, so it can be
    // moved and resized in the player (handles) and in Effect Controls.
    // Re-rendering the card (scores, Edit) keeps the clip's filters.
    const int index = track >= 0 ? clipIndexAtPosition(track, m_position) : -1;
    auto info = index >= 0 ? m_model.getClipInfo(track, index) : nullptr;
    if (info && info->producer && info->producer->is_valid()) {
        Mlt::Filter filter(MLT.profile(), "affine");
        if (filter.is_valid()) {
            const auto props = affine();
            for (auto it = props.cbegin(); it != props.cend(); ++it)
                if (it.key() != "mlt_service")
                    filter.set(it.key().toUtf8().constData(), it.value().toUtf8().constData());
            filter.set("transition.rect", "0 0 " + QByteArray::number(MLT.profile().width()) + " "
                                              + QByteArray::number(MLT.profile().height()) + " 1");
            filter.set("transition.fix_rotate_x", 0);
            filter.set(kShotcutHashProperty, QUuid::createUuid().toByteArray().constData());
            filter.set_in_and_out(info->producer->get_in(), info->producer->get_out());
            info->producer->attach(filter);
            m_model.filterAddedOrRemoved(info->producer);
        }
        setCurrentTrack(track);
        setSelection({QPoint(index, track)});
        emitSelectedFromSelection();
        MLT.refreshConsumer();
    }
    emit showStatusMessage(kind == "scoreboard"
        ? tr("Drag the scoreboard in the player to move or resize it. Move to a kill and use L +1 / R +1 on the clip.")
        : tr("Stat card added. Drag it in the player to move or resize it; right-click it to edit."));
}

// Patti'studio: keep a kill to one menu action. Use the clip's source time
// so moving, splitting or trimming its left edge does not move older scores.
void TimelineDock::scoreAtPlayhead(int trackIndex, int clipIndex, bool right)
{
    if (!isStatCard(trackIndex, clipIndex))
        return;
    setSelection(QList<QPoint>() << QPoint(clipIndex, trackIndex));
    scorePoint(right);
}

void TimelineDock::scorePoint(bool right)
{
    if (m_selection.selectedClips.isEmpty())
        return;
    const QPoint selected = m_selection.selectedClips.first();
    const int row = selected.y(), index = selected.x();
    if (!isStatCard(row, index))
        return;
    if (isTrackLocked(row)) {
        emit warnTrackLocked(row);
        return;
    }
    auto info = m_model.getClipInfo(row, index);
    if (!info || m_position < info->start || m_position >= info->start + info->frame_count) {
        emit showStatusMessage(tr("Place the playhead inside the scoreboard clip first."));
        return;
    }
    auto producer = producerForClip(row, index);
    StatCard::Card card;
    if (!StatCardClip::readSettings(producer, &card) || card.kind != "scoreboard")
        return;
    const auto us = qRound64((info->frame_in + m_position - info->start) * 1000000.0
                             / MLT.profile().fps());
    auto value = card.scoreAt(us);
    int &points = right ? value.second : value.first;
    if (points >= 999)
        return;
    ++points;
    card.setScore(us, value);
    const auto xml = StatCardClip::producerXml(card, info->frame_count, &MAIN, info->frame_in);
    if (xml.isEmpty()) {
        emit showStatusMessage(tr("Could not render the scoreboard. The score is unchanged."));
        return;
    }
    auto command = new Timeline::ReplaceCommand(m_model, row, index, xml);
    command->setText(tr("Change score"));
    MAIN.undoStack()->push(command);
    emit showStatusMessage(tr("Score from here: %1 - %2").arg(value.first).arg(value.second));
}

void TimelineDock::editStatCard(int trackIndex, int clipIndex)
{
    if (trackIndex < 0 || clipIndex < 0) {
        if (m_selection.selectedClips.isEmpty())
            return;
        trackIndex = m_selection.selectedClips.first().y();
        clipIndex = m_selection.selectedClips.first().x();
    }
    if (!isStatCard(trackIndex, clipIndex))
        return;
    if (isTrackLocked(trackIndex)) {
        emit warnTrackLocked(trackIndex);
        return;
    }
    Mlt::Producer producer = producerForClip(trackIndex, clipIndex);
    StatCard::Card settings;
    if (!StatCardClip::readSettings(producer, &settings))
        return;
    const bool panelFill = settings.panelFill; // off while a layer is clipped to it
    // The exit animation ends with the clip, however it was trimmed.
    const auto info = m_model.getClipInfo(trackIndex, clipIndex);
    if (!info)
        return;
    const int frames = info->frame_count;
    const int sourceIn = settings.kind == "scoreboard" ? info->frame_in : 0;
    const int playhead = m_position - info->start;
    settings.durationSeconds = frames / MLT.profile().fps();
    // A layer clipped to this card takes the card's new shape.
    const int below = trackIndex + 1;
    bool maskBelow = false;
    if (!panelFill && below < m_model.trackList().size()) {
        std::unique_ptr<Mlt::Producer> track(
            m_model.tractor()->track(m_model.trackList().at(below).mlt_index));
        for (int i = 0; track && i < track->filter_count(); ++i) {
            std::unique_ptr<Mlt::Filter> filter(track->filter(i));
            if (filter && filter->get_int(StatCardMaskCommand::kStatCardMaskProperty))
                maskBelow = true;
        }
    }
    StatCardDialog dialog(settings, true, &MAIN, playhead, sourceIn, frames);
    for (;;) {
        if (dialog.exec() != QDialog::Accepted)
            return;
        settings = dialog.settings();
        settings.panelFill = panelFill;
        if (!maskBelow || canShareCardMask(trackIndex, clipIndex, settings))
            break;
        QMessageBox::information(&MAIN, tr("Shared background"),
                                 tr("Cards on this track share one background mask. "
                                    "Keep the same panel size, position and corner radius, "
                                    "or release the background before changing the layout."));
    }
    const QString xml = StatCardClip::producerXml(settings, frames, &MAIN, sourceIn);
    if (xml.isEmpty()) {
        if (settings.kind == "scoreboard")
            emit showStatusMessage(tr("Could not render the scoreboard. The original clip is unchanged."));
        return;
    }
    QSettings().setValue(lastCardKey(settings.kind),
                         QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact));
    if (!maskBelow) {
        MAIN.undoStack()->push(new Timeline::ReplaceCommand(m_model, trackIndex, clipIndex, xml));
        return;
    }
    const QString mask = StatCardClip::maskPath(settings, &MAIN);
    if (mask.isEmpty()) {
        emit showStatusMessage(tr("Could not update the panel mask. The original card is unchanged."));
        return;
    }
    const QString cardJson = QString::fromUtf8(
        QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact));
    MAIN.undoStack()->beginMacro(tr("Edit stat card"));
    MAIN.undoStack()->push(new Timeline::ReplaceCommand(m_model, trackIndex, clipIndex, xml));
    MAIN.undoStack()->push(new StatCardMaskCommand(m_model, below, QString(), QString(), false));
    MAIN.undoStack()->push(new StatCardMaskCommand(m_model, below, mask, cardJson, true));
    MAIN.undoStack()->endMacro();
}

// Like Alt+click between two layers in Photoshop: the layer above a stat card
// shows only inside the card's panel, under the card's text, icons and bars.
// Here that means: the upper track gets a mask of the panel shape and moves
// below the card track, and the card stops painting its panel. Alt+click the
// card track again to undo it (or Ctrl+Z).
void TimelineDock::toggleClipToLayerBelow(int trackIndex)
{
    const TrackList &tracks = m_model.trackList();
    // Alt+click works on either of the two layers: on the card's own track it
    // takes the layer right above it (or releases the one clipped below it).
    if (trackIndex >= 0 && trackIndex < tracks.size()
        && tracks.at(trackIndex).type == VideoTrackType) {
        auto hasCard = [this](int track) {
            for (int i = 0; i < clipCount(track); ++i)
                if (isStatCard(track, i))
                    return true;
            return false;
        };
        auto masked = [this, &tracks](int track) {
            if (track < 0 || track >= tracks.size())
                return false;
            std::unique_ptr<Mlt::Producer> producer(
                m_model.tractor()->track(tracks.at(track).mlt_index));
            for (int i = 0; producer && i < producer->filter_count(); ++i) {
                std::unique_ptr<Mlt::Filter> filter(producer->filter(i));
                if (filter && filter->get_int(StatCardMaskCommand::kStatCardMaskProperty))
                    return true;
            }
            return false;
        };
        const bool below = trackIndex + 1 < tracks.size()
                           && tracks.at(trackIndex + 1).type == VideoTrackType;
        const bool above = trackIndex > 0 && tracks.at(trackIndex - 1).type == VideoTrackType;
        if (hasCard(trackIndex)) {
            // The card track: release the layer under it, or take the one above.
            if (!(below && masked(trackIndex + 1)) && above)
                trackIndex -= 1;
        } else if (masked(trackIndex) && above && hasCard(trackIndex - 1)) {
            // The clipped layer itself: release it.
            trackIndex -= 1;
        }
    }
    if (trackIndex < 0 || trackIndex + 1 >= tracks.size()
        || tracks.at(trackIndex).type != VideoTrackType
        || tracks.at(trackIndex + 1).type != VideoTrackType) {
        emit showStatusMessage(tr("Put a picture or video on the track right above a stat card, "
                                  "then Alt+click either track's header."));
        return;
    }
    const int upper = trackIndex;
    const int lower = trackIndex + 1;
    if (isTrackLocked(upper) || isTrackLocked(lower)) {
        emit warnTrackLocked(isTrackLocked(upper) ? upper : lower);
        return;
    }
    auto cardsOn = [this](int track) {
        QList<int> cards;
        for (int i = 0; i < clipCount(track); ++i)
            if (isStatCard(track, i))
                cards << i;
        return cards;
    };
    auto hasMask = [this](int track) {
        std::unique_ptr<Mlt::Producer> producer(
            m_model.tractor()->track(m_model.trackList().at(track).mlt_index));
        if (!producer || !producer->is_valid())
            return false;
        for (int i = 0; i < producer->filter_count(); ++i) {
            std::unique_ptr<Mlt::Filter> filter(producer->filter(i));
            if (filter && filter->get_int(StatCardMaskCommand::kStatCardMaskProperty))
                return true;
        }
        return false;
    };
    // Render every card first: nothing changes if the user cancels.
    auto cardXml = [this](int track, const QList<int> &cards, bool panelFill) {
        QList<QPair<int, QString>> result;
        for (int clip : cards) {
            Mlt::Producer producer = producerForClip(track, clip);
            StatCard::Card settings;
            if (!StatCardClip::readSettings(producer, &settings))
                return QList<QPair<int, QString>>();
            settings.panelFill = panelFill;
            auto info = m_model.getClipInfo(track, clip);
            const QString xml = StatCardClip::producerXml(settings,
                                                          info ? info->frame_count : 1,
                                                          &MAIN,
                                                          info ? info->frame_in : 0);
            if (xml.isEmpty())
                return QList<QPair<int, QString>>();
            result << qMakePair(clip, xml);
        }
        return result;
    };

    const QList<int> upperCards = cardsOn(upper);
    if (!upperCards.isEmpty() && hasMask(lower)) {
        // Already clipped: the card is on top. Release the layer below it.
        const auto xmls = cardXml(upper, upperCards, true);
        if (xmls.isEmpty())
            return;
        MAIN.undoStack()->beginMacro(tr("Release layer from stat card"));
        for (const auto &pair : xmls)
            MAIN.undoStack()->push(
                new Timeline::ReplaceCommand(m_model, upper, pair.first, pair.second));
        MAIN.undoStack()->push(new StatCardMaskCommand(m_model, lower, QString(), QString(), false));
        MAIN.undoStack()->push(new Timeline::MoveTrackCommand(m_model, lower, upper));
        MAIN.undoStack()->endMacro();
        emit showStatusMessage(tr("The layer is no longer clipped to the stat card."));
        return;
    }
    const QList<int> lowerCards = cardsOn(lower);
    if (lowerCards.isEmpty()) {
        emit showStatusMessage(tr("Put a picture or video on the track right above a stat card, "
                                  "then Alt+click either track's header."));
        return;
    }
    Mlt::Producer first = producerForClip(lower, lowerCards.first());
    StatCard::Card settings;
    if (!StatCardClip::readSettings(first, &settings))
        return;
    if (!canShareCardMask(lower, lowerCards.first(), settings))
        return;
    settings.panelFill = false;
    const QString mask = StatCardClip::maskPath(settings, &MAIN);
    if (mask.isEmpty()) {
        emit showStatusMessage(tr("The card mask was not created. The tracks are unchanged."));
        return;
    }
    const QString cardJson = QString::fromUtf8(
        QJsonDocument(settings.toJson()).toJson(QJsonDocument::Compact));
    const auto xmls = cardXml(lower, lowerCards, false);
    if (xmls.isEmpty())
        return;
    MAIN.undoStack()->beginMacro(tr("Clip layer to stat card"));
    for (const auto &pair : xmls)
        MAIN.undoStack()->push(new Timeline::ReplaceCommand(m_model, lower, pair.first, pair.second));
    MAIN.undoStack()->push(new StatCardMaskCommand(m_model, upper, mask, cardJson, true));
    MAIN.undoStack()->push(new Timeline::MoveTrackCommand(m_model, upper, lower));
    MAIN.undoStack()->endMacro();
    emit showStatusMessage(tr("The layer is now the stat card's background. Alt+click the card "
                              "track to release it."));
}
