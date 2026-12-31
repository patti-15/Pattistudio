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

#include "gamingtoolkitdock.h"

#include "dialogs/headtoheaddialog.h"
#include "dialogs/tiersdialog.h"
#include "docks/timelinedock.h"
#include "mainwindow.h"

// Patti'studio: meme caption controls.
#include "gamingtemplatebuilder.h"
#include "mltcontroller.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QAction>
#include <QIcon>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
const char *kStyle = "QWidget#gamingToolkit { background: #1b1b1f; }"
                     " QLabel#gtSection { color: #e01f3d; font-weight: bold; letter-spacing: 1px;"
                     " padding: 10px 4px 4px 4px; }"
                     " QToolButton#gtCard { background: #26262b; border: 1px solid #34343a;"
                     " border-radius: 8px; color: #e8e8ec; padding: 8px; text-align: left; }"
                     " QToolButton#gtCard:hover { background: #2f2f35; border-color: #8a1426; }"
                     " QToolButton#gtCard:pressed { background: #3a1018; border-color: #e01f3d; }"
                     " QLabel#gtHint { color: #8c8c96; padding: 4px; }";
} // namespace

GamingToolkitDock::GamingToolkitDock(QWidget *parent)
    : QDockWidget(tr("Gaming Toolkit"), parent)
{
    setObjectName("GamingToolkitDock");
    toggleViewAction()->setIcon(QIcon::fromTheme("pattistudio-rail-gaming"));
    auto scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto body = new QWidget;
    body->setObjectName("gamingToolkit");
    body->setStyleSheet(kStyle);
    m_layout = new QVBoxLayout(body);
    m_layout->setContentsMargins(8, 4, 8, 8);
    m_layout->setSpacing(6);
    scroll->setWidget(body);
    setWidget(scroll);
    build();
}

QList<GamingToolkitDock::Tool> GamingToolkitDock::tools()
{
    // Only tools that work are listed; the templates and the Callout
    // Builder join as they are finished (owner spec: no placeholder
    // buttons).
    QList<Tool> list;
    list << Tool{"h2h",
                 "templates",
                 tr("Head to Head"),
                 tr("Two runs side by side with their own timers and a results screen."),
                 "pattistudio-toolkit-h2h",
                 [this]() {
                     HeadToHeadDialog dialog(this);
                     if (dialog.exec() == QDialog::Accepted)
                         emit statusMessage(tr("Head to Head added: every part is on its own track "
                                               "and its settings are in Effect Controls."));
                 }};
    // Patti'studio: quick access to the series rating graphic.
    list << Tool{"prism", "templates", tr("How Good Is It?"),
                 tr("Prism ratings, icons and animated score bars."), "pattistudio-toolkit-prism",
                 [] { MAIN.timelineDock()->addStatCard("prism", "stats"); }};
    list << Tool{"tiers",
                 "templates",
                 tr("Cheap / Mid / Expensive"),
                 tr("Three builds compared: videos, info cards, prices and stats."),
                 "pattistudio-toolkit-tiers",
                 [this]() {
                     TiersDialog dialog(this);
                     if (dialog.exec() == QDialog::Accepted)
                         emit statusMessage(tr("Cheap / Mid / Expensive added: every card, picture and "
                                               "video is on its own track and stays editable."));
                 }};
    // Patti'studio: each word stays independently trimmable on one caption track.
    list << Tool{"captions", "tools", tr("Meme Captions"),
                 tr("Pop each word, punch in a line or slide it up at the playhead."),
                 "pattistudio-toolkit-callout", [this] {
        using namespace GamingTemplates::Builder;
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Meme Captions"));
        auto form = new QFormLayout(&dialog);
        auto line = new QLineEdit;
        line->setMinimumWidth(320);
        line->setMaxLength(180);
        line->setPlaceholderText(tr("Type a short caption"));
        form->addRow(tr("Text"), line);
        auto style = new QComboBox;
        style->addItems({tr("Word by word • Pop"), tr("Punchline • Pop"), tr("Slide up")});
        form->addRow(tr("Effect"), style);
        auto color = new QComboBox;
        color->addItem(tr("White"), QColor("#ffffff"));
        color->addItem(tr("Gold"), QColor("#ffda39"));
        color->addItem(tr("Ice blue"), QColor("#79e6ff"));
        form->addRow(tr("Fill"), color);
        auto size = new QSpinBox;
        size->setRange(24, 160);
        size->setValue(88);
        form->addRow(tr("Size at 1080p"), size);
        auto duration = new QDoubleSpinBox;
        duration->setRange(.2, 30);
        duration->setSingleStep(.05);
        duration->setValue(1.5);
        duration->setSuffix(tr(" s"));
        form->addRow(tr("Total duration"), duration);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        form->addRow(buttons);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        connect(line, &QLineEdit::textChanged, &dialog, [buttons](const QString &value) {
            buttons->button(QDialogButtonBox::Ok)->setEnabled(!value.trimmed().isEmpty());
        });
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const auto text = line->text().simplified();
        const auto parts = style->currentIndex() == 0 ? text.split(' ') : QStringList{text};
        const int frames = qRound(duration->value() * MLT.profile().fps());
        if (frames < parts.size() * 3) {
            emit statusMessage(tr("Increase the duration to allow at least three frames per word."));
            return;
        }
        QList<Layer> layers;
        for (int i = 0; i < parts.size(); ++i) {
            const int start = frames * i / parts.size();
            const int length = frames * (i + 1) / parts.size() - start;
            const auto xml = captionClip(parts[i], length, size->value(),
                                         color->currentData().value<QColor>(), style->currentIndex() == 2);
            layers << Layer{parts[i], xml, start, tr("Captions")};
        }
        const auto error = place(tr("Add meme captions"), layers);
        emit statusMessage(error.isEmpty() ? tr("Trim caption clips to sync with speech.") : error);
    }};
    // Patti'studio: expose both clip masking tools in Gaming.
    list << Tool{"character", "masks", tr("Cut Out Moving Character"),
                 tr("Track a character and remove its background."), "pattistudio-toolkit-character",
                 [] { MAIN.timelineDock()->cutOutCharacter(); }};
    list << Tool{"region", "masks", tr("Region Mask"),
                 tr("Mark a range, then copy or erase an area."), "pattistudio-toolkit-region",
                 [] { MAIN.timelineDock()->regionMask(); }};
    list << Tool{"path",
                 "tools",
                 tr("Animated Path"),
                 tr("Draw a route on the player; it draws itself along the way."),
                 "pattistudio-toolkit-path",
                 [this]() {
                     if (MAIN.timelineDock()->addToolkitLayer("pattistudio_path",
                                                              "pattistudioPath",
                                                              tr("Animated Path"),
                                                              6.0))
                         emit statusMessage(
                             tr("Animated Path added. Click on the player to add route points "
                                "(or choose Freehand in Effect Controls and drag)."));
                 }};
    list << Tool{"callout",
                 "tools",
                 tr("Callout Builder"),
                 tr("Point at a character, item or skill: target, line and text box."),
                 "pattistudio-toolkit-callout",
                 [this]() {
                     if (MAIN.timelineDock()->addToolkitLayer("pattistudio_callout",
                                                              "pattistudioCallout",
                                                              tr("Callout"),
                                                              4.0,
                                                              {{"text", tr("Your text here")}}))
                         emit statusMessage(tr("Callout added. Drag the red target and the box on the "
                                               "player; type the text in Effect Controls."));
                 }};
    return list;
}

void GamingToolkitDock::build()
{
    auto add = [this](const QString &title, const QString &section) {
        QList<Tool> in;
        for (const auto &t : tools())
            if (t.section == section)
                in << t;
        if (in.isEmpty())
            return;
        auto label = new QLabel(title);
        label->setObjectName("gtSection");
        m_layout->addWidget(label);
        for (const auto &t : std::as_const(in))
            m_layout->addWidget(card(t));
    };
    add(tr("MASKS"), "masks");
    add(tr("TEMPLATES"), "templates");
    add(tr("VISUAL TOOLS"), "tools");
    auto hint = new QLabel(tr("Select a video clip for masking. Templates start at the playhead."));
    hint->setObjectName("gtHint");
    hint->setWordWrap(true);
    m_layout->addWidget(hint);
    m_layout->addStretch(1);
}

QWidget *GamingToolkitDock::card(const Tool &tool)
{
    auto button = new QToolButton;
    button->setObjectName("gtCard");
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    const QSize thumb(112, 63);
    button->setIcon(QIcon(preview(tool.id, thumb, devicePixelRatioF())));
    button->setIconSize(tool.section == "masks" ? QSize(80, 45) : thumb);
    button->setText(tool.title + "\n" + tool.description);
    button->setToolTip(tool.description);
    button->setMinimumHeight(button->iconSize().height() + 18);
    button->setCursor(Qt::PointingHandCursor);
    const auto run = tool.run;
    connect(button, &QToolButton::clicked, this, [run]() {
        if (run)
            run();
    });
    return button;
}

QPixmap GamingToolkitDock::preview(const QString &id, const QSize &size, qreal dpr)
{
    QPixmap pixmap(size * dpr);
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r(QPointF(0, 0), QSizeF(size));
    QPainterPath frame;
    frame.addRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);
    QLinearGradient bg(r.topLeft(), r.bottomRight());
    bg.setColorAt(0, QColor(0x2c, 0x30, 0x3a));
    bg.setColorAt(1, QColor(0x14, 0x16, 0x1c));
    p.fillPath(frame, bg);
    p.setClipPath(frame);
    const QColor red(0xe0, 0x1f, 0x3d);
    if (id == "prism") {
        p.fillRect(r, QColor("#10162e"));
        for (int i = 0; i < 4; ++i) {
            QLinearGradient gradient(20, 0, 96, 0);
            gradient.setColorAt(0, QColor("#946bff"));
            gradient.setColorAt(1, QColor("#3cf1ff"));
            p.fillRect(QRectF(8, 10 + i * 12, 7, 7), QColor("#deeaff"));
            for (int j = 0; j < 10; ++j)
                p.fillRect(QRectF(21 + 8 * j, 10 + i * 12, 6, 7),
                           j < 9 - i * 3 % 5 ? QBrush(gradient) : QBrush(QColor("#293353")));
        }
    }
    if (id == "region" || id == "character") {
        for (int x = 0; x < 112; x += 8)
            for (int y = 0; y < 64; y += 8)
                if ((x + y) % 16)
                    p.fillRect(x, y, 8, 8, QColor(255, 255, 255, 15));
        p.setPen(QPen(QColor("#57efce"), 1.5, Qt::DashLine));
        p.drawRoundedRect(QRectF(24, 9, 64, 45), 3, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#77e9ff"));
        if (id == "character") {
            p.drawEllipse(QPointF(56, 24), 8, 8);
            p.drawRoundedRect(QRectF(40, 34, 32, 13), 6, 6);
        } else {
            p.drawEllipse(QPointF(56, 32), 23, 15);
        }
    }
    if (id == QLatin1String("path")) {
        // A dungeon-map feel: a few rooms and a glowing route with an arrow.
        p.setPen(QPen(QColor(255, 255, 255, 40), 1));
        p.drawRect(QRectF(r.width() * 0.08, r.height() * 0.2, r.width() * 0.25, r.height() * 0.35));
        p.drawRect(QRectF(r.width() * 0.62, r.height() * 0.12, r.width() * 0.3, r.height() * 0.3));
        p.drawRect(QRectF(r.width() * 0.45, r.height() * 0.6, r.width() * 0.3, r.height() * 0.3));
        QPainterPath route;
        route.moveTo(r.width() * 0.18, r.height() * 0.42);
        route.cubicTo(r.width() * 0.35, r.height() * 0.95, r.width() * 0.55, r.height() * 0.2,
                      r.width() * 0.78, r.height() * 0.3);
        p.setPen(QPen(QColor(224, 31, 61, 90), 6, Qt::SolidLine, Qt::RoundCap));
        p.drawPath(route);
        p.setPen(QPen(red, 2.2, Qt::DashLine, Qt::FlatCap));
        p.drawPath(route);
        const QPointF tip(r.width() * 0.8, r.height() * 0.29);
        QPainterPath head;
        head.moveTo(tip + QPointF(4, -1));
        head.lineTo(tip + QPointF(-5, -6));
        head.lineTo(tip + QPointF(-4, 5));
        head.closeSubpath();
        p.fillPath(head, red);
    }
    if (id == QLatin1String("h2h")) {
        // Two halves, a divider and a timer in each.
        const QRectF left(0, 0, r.width() / 2, r.height()), right(r.width() / 2, 0, r.width() / 2, r.height());
        p.fillRect(left.adjusted(3, 8, -3, -8), QColor("#16456a"));
        p.fillRect(right.adjusted(3, 8, -3, -8), QColor("#622142"));
        p.fillRect(QRectF(r.width() / 2 - 1, 0, 2, r.height()), red);
        p.setPen(QPen(QColor(235, 235, 240), 1.4));
        p.drawLine(QPointF(left.left() + 7, 15), QPointF(left.left() + 30, 15));
        p.drawLine(QPointF(right.right() - 30, 15), QPointF(right.right() - 7, 15));
        QFont f = p.font();
        f.setPixelSize(9);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(255, 255, 255));
        p.drawText(left.adjusted(6, 0, 0, -11), Qt::AlignLeft | Qt::AlignBottom, "01:42.10");
        p.drawText(right.adjusted(0, 0, -6, -11), Qt::AlignRight | Qt::AlignBottom, "01:49.55");
    }
    if (id == QLatin1String("tiers")) {
        // Three cards with colored headers: green, orange, red.
        const QColor colors[3] = {QColor(46, 204, 64), QColor(255, 168, 0), red};
        const double w = (r.width() - 16) / 3;
        for (int i = 0; i < 3; ++i) {
            const QRectF c(4 + i * (w + 4), 8, w, r.height() - 16);
            QPainterPath card;
            card.addRoundedRect(c, 3, 3);
            p.fillPath(card, QColor(20, 20, 24, 235));
            p.save();
            p.setClipPath(card);
            p.fillRect(QRectF(c.topLeft(), QSizeF(c.width(), 9)), colors[i]);
            p.restore();
            p.setPen(QPen(colors[i], 1));
            p.drawPath(card);
            p.setPen(QPen(QColor(235, 235, 240, 200), 1.4));
            for (int l = 0; l < 3; ++l)
                p.drawLine(QPointF(c.left() + 5, c.top() + 20 + l * 9), QPointF(c.right() - 5 - (l % 2) * 6, c.top() + 20 + l * 9));
        }
    }
    if (id == QLatin1String("callout")) {
        const QPointF target(r.width() * 0.3, r.height() * 0.68);
        p.setPen(QPen(QColor(255, 255, 255, 50), 1));
        p.drawEllipse(target, 9, 12); // a character silhouette
        p.setPen(QPen(red, 1.6));
        p.drawEllipse(target, 4, 4);
        p.drawPolyline(QPolygonF{target + QPointF(4, 0), QPointF(r.width() * 0.5, target.y()),
                                 QPointF(r.width() * 0.5, r.height() * 0.3), QPointF(r.width() * 0.56, r.height() * 0.3)});
        const QRectF box(r.width() * 0.56, r.height() * 0.16, r.width() * 0.38, r.height() * 0.28);
        QPainterPath b;
        b.addRoundedRect(box, 3, 3);
        p.fillPath(b, QColor(20, 20, 24, 230));
        p.setPen(QPen(red, 1.2));
        p.drawPath(b);
        p.setPen(QPen(QColor(235, 235, 240), 1.6));
        p.drawLine(QPointF(box.left() + 5, box.top() + 6), QPointF(box.right() - 8, box.top() + 6));
        p.drawLine(QPointF(box.left() + 5, box.top() + 11), QPointF(box.right() - 16, box.top() + 11));
    }
    p.setClipping(false);
    p.setPen(QPen(QColor(0x34, 0x34, 0x3a), 1));
    p.drawPath(frame);
    return pixmap;
}
