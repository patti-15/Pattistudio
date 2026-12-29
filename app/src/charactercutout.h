/*
 * Copyright (c) 2026 Patti'studio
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

#ifndef CHARACTERCUTOUT_H
#define CHARACTERCUTOUT_H

#include <QDialog>
#include <QImage>
#include <QMap>
#include <QRect>

#include <functional>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;
class TimelineDock;
class QProcess;

// Patti'studio: "Cut Out Moving Character" on a timeline video clip. The
// user draws a box round the character on the clip's first frame (and, where
// the tracker would lose it, again on later frames); the
// cut-out (tracking + GrabCut, all on this computer) runs in the bundled
// Pattimage.exe without a window (Pattimage --cut-out-job) and the clip with
// transparency goes on the track above or into Media > Saved Cuts.
namespace CharacterCutout {

/// Starts the cut-out for the clip; reports problems in the status bar.
void start(TimelineDock *timeline, int trackIndex, int clipIndex);

/// The auras offered round the character (same names as Pattimage).
QStringList auras();
void configureWorker(QProcess *process, const QString &exe);

} // namespace CharacterCutout

class QLabel;
class QPushButton;
class QSlider;

class CharacterBoxDialog : public QDialog
{
    Q_OBJECT
public:
    /// `frameAt(n)` gives frame n of the clip (0 = its first frame).
    CharacterBoxDialog(std::function<QImage(int)> frameAt,
                       int frameCount,
                       double fps,
                       QWidget *parent = nullptr);
    CharacterBoxDialog(const QImage &frame, QWidget *parent = nullptr);
    /// The box on the first frame, in the frame's pixels (empty if none).
    QRect box() const;
    void setBox(const QRect &box);
    /// Every box drawn, by clip frame (0 = first frame).
    QMap<int, QRect> boxes() const { return m_boxes; }
    /// "0:x,y,w,h;90:x,y,w,h" for Pattimage --cut-out-job.
    QString boxesArgument() const;
    QString aura() const;
    // Patti'studio: use the same worker options in the sample and final cut.
    QStringList options() const;
    bool saveToCuts() const;
    void enablePreview(const QString &exe, const QString &source, double start);

private:
    void showFrame(int frame);
    void onBoxDrawn(const QRect &box);
    void updateInfo();

    class Picture;
    Picture *m_picture;
    QComboBox *m_aura;
    QComboBox *m_quality;
    QCheckBox *m_guided;
    QCheckBox *m_saveToCuts;
    QPushButton *m_prevBox;
    QPushButton *m_nextBox;
    QDoubleSpinBox *m_feather;
    QSpinBox *m_margin;
    QPushButton *m_preview;
    QSlider *m_slider{nullptr};
    QLabel *m_position{nullptr};
    QLabel *m_info{nullptr};
    QPushButton *m_clear{nullptr};
    std::function<QImage(int)> m_frameAt;
    int m_frameCount{1};
    double m_fps{30.0};
    int m_frame{0};
    QMap<int, QRect> m_boxes;
};

#endif // CHARACTERCUTOUT_H
