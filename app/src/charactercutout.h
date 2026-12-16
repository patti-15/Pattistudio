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
#include <QRect>

class QComboBox;
class TimelineDock;

// Patti'studio: "Cut Out Moving Character" on a timeline video clip. The
// user draws a box round the character on the clip's first frame; the
// cut-out (tracking + GrabCut, all on this computer) runs in the bundled
// Pattimage.exe without a window (Pattimage --cut-out-job) and the clip with
// transparency goes on the track above, at the same place.
namespace CharacterCutout {

/// Starts the cut-out for the clip; reports problems in the status bar.
void start(TimelineDock *timeline, int trackIndex, int clipIndex);

/// The auras offered round the character (same names as Pattimage).
QStringList auras();

} // namespace CharacterCutout

class CharacterBoxDialog : public QDialog
{
    Q_OBJECT
public:
    CharacterBoxDialog(const QImage &frame, QWidget *parent = nullptr);
    /// The box in the frame's pixels (empty if none drawn).
    QRect box() const;
    void setBox(const QRect &box);
    QString aura() const;

private:
    class Picture;
    Picture *m_picture;
    QComboBox *m_aura;
};

#endif // CHARACTERCUTOUT_H
