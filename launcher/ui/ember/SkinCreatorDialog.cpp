// SPDX-License-Identifier: GPL-3.0-only
#include "SkinCreatorDialog.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include <QVBoxLayout>

namespace ember {

namespace {

// One box of the player model in the 64 by 64 skin picture: where it starts, its width, height and depth.
struct Box {
    const char* name;
    int u, v, w, h, d;
    bool overlay;
    bool arm;
};

const Box kBoxes[] = {
    { "Head", 0, 0, 8, 8, 8, false, false },          { "Hat layer", 32, 0, 8, 8, 8, true, false },
    { "Body", 16, 16, 8, 12, 4, false, false },       { "Jacket layer", 16, 32, 8, 12, 4, true, false },
    { "Right arm", 40, 16, 4, 12, 4, false, true },   { "Right sleeve layer", 40, 32, 4, 12, 4, true, true },
    { "Left arm", 32, 48, 4, 12, 4, false, true },    { "Left sleeve layer", 48, 48, 4, 12, 4, true, true },
    { "Right leg", 0, 16, 4, 12, 4, false, false },   { "Right pants layer", 0, 32, 4, 12, 4, true, false },
    { "Left leg", 16, 48, 4, 12, 4, false, false },   { "Left pants layer", 0, 48, 4, 12, 4, true, false },
};
const char* kFaceNames[] = { "top", "bottom", "right side", "front", "left side", "back" };
// Pairs of boxes that "Paint both sides" mirrors (indices into kBoxes).
const int kMirror[][2] = { { 4, 6 }, { 5, 7 }, { 8, 10 }, { 9, 11 } };

bool s_slim = false;

int boxWidth(const Box& b)
{
    return b.arm && s_slim ? 3 : b.w;
}

// The six faces of a box: top, bottom, right, front, left, back.
QRect face(const Box& b, int f)
{
    const int w = boxWidth(b), h = b.h, d = b.d, u = b.u, v = b.v;
    switch (f) {
        case 0:
            return { u + d, v, w, d };
        case 1:
            return { u + d + w, v, w, d };
        case 2:
            return { u, v + d, d, h };
        case 3:
            return { u + d, v + d, w, h };
        case 4:
            return { u + d + w, v + d, d, h };
        default:
            return { u + 2 * d + w, v + d, w, h };
    }
}

bool findFace(QPoint p, int* box, int* f)
{
    for (int i = 0; i < int(std::size(kBoxes)); i++)
        for (int j = 0; j < 6; j++)
            if (face(kBoxes[i], j).contains(p)) {
                *box = i;
                *f = j;
                return true;
            }
    return false;
}

QColor shade(const QColor& c, double k)
{
    return QColor(qBound(0, int(c.red() * k), 255), qBound(0, int(c.green() * k), 255), qBound(0, int(c.blue() * k), 255), c.alpha());
}

// A small, even texture so flat colours don't look like plastic.
QColor grain(const QColor& c, int x, int y)
{
    const unsigned hsh = unsigned(x * 73856093) ^ unsigned(y * 19349663);
    return shade(c, 0.94 + double(hsh % 13) / 100.0);
}

}  // namespace

QImage SkinCreatorDialog::baseSkin(int style, const QColor& skinTone, const QColor& hair, const QColor& shirt, const QColor& pants)
{
    QImage img(64, 64, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    if (style == 2)
        return img;
    const QColor shoes(48, 44, 46), eyeWhite(236, 236, 236), iris(52, 92, 150), mouth = shade(skinTone, 0.78);
    const bool wasSlim = s_slim;
    s_slim = false;
    auto paint = [&](int boxIndex, auto colourAt) {
        const Box& b = kBoxes[boxIndex];
        for (int f = 0; f < 6; f++) {
            const QRect r = face(b, f);
            for (int y = r.top(); y <= r.bottom(); y++)
                for (int x = r.left(); x <= r.right(); x++) {
                    const QColor c = colourAt(f, x - r.left(), y - r.top(), r.width());
                    if (c.isValid())
                        img.setPixelColor(x, y, grain(c, x, y));
                }
        }
    };
    // Head: hair on top and over the back and sides, a face in front.
    paint(0, [&](int f, int x, int y, int) -> QColor {
        if (f == 0)
            return hair;
        if (f == 1)
            return skinTone;
        if (f == 5)
            return y < 6 ? hair : shade(hair, 0.85);
        if (f == 2 || f == 4)
            return y < 3 || (f == 2 ? x < 3 : x > 4) ? hair : skinTone;
        // front
        if (y < 2 || (y == 2 && (x == 0 || x == 7)))
            return hair;
        if (y == 4 && (x == 1 || x == 6))
            return eyeWhite;
        if (y == 4 && (x == 2 || x == 5))
            return iris;
        if (y == 6 && (x == 3 || x == 4))
            return mouth;
        return skinTone;
    });
    // Body: a shirt with a belt line at the bottom.
    paint(2, [&](int f, int, int y, int) -> QColor {
        if (f == 1)
            return pants;
        if (f == 0)
            return shirt;
        return y >= 11 ? shade(pants, 0.8) : (y == 0 ? shade(shirt, 1.1) : shirt);
    });
    // Arms: short sleeves, then skin.
    for (int a : { 4, 6 })
        paint(a, [&](int f, int, int y, int) -> QColor {
            if (f == 0)
                return shirt;
            if (f == 1)
                return skinTone;
            return y < 4 ? (y == 3 ? shade(shirt, 0.85) : shirt) : skinTone;
        });
    // Legs: trousers and shoes.
    for (int l : { 8, 10 })
        paint(l, [&](int f, int, int y, int) -> QColor {
            if (f == 0)
                return pants;
            if (f == 1)
                return shoes;
            return y >= 9 ? shoes : pants;
        });
    if (style == 1) {
        // A hood on the hat layer that frames the face.
        const QColor hood = shade(shirt, 0.9);
        paint(1, [&](int f, int x, int y, int w) -> QColor {
            if (f == 1)
                return {};
            if (f == 3)
                return y == 0 || ((x == 0 || x == w - 1) && y < 7) ? hood : QColor();
            return hood;
        });
        // A pocket on the jacket layer.
        paint(3, [&](int f, int x, int y, int) -> QColor {
            if (f == 3 && y >= 6 && y <= 8 && x >= 2 && x <= 5)
                return shade(shirt, 0.8);
            return {};
        });
    }
    s_slim = wasSlim;
    return img;
}

// ---- Canvas -------------------------------------------------------------------------------------

SkinCanvas::SkinCanvas(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(64 * 6, 64 * 6);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCursor(Qt::CrossCursor);
    m_img = QImage(64, 64, QImage::Format_ARGB32);
    m_img.fill(Qt::transparent);
}

void SkinCanvas::setImage(const QImage& img, bool keepUndo)
{
    if (keepUndo)
        pushUndo();
    else
        m_undo.clear();
    m_redo.clear();
    QImage i = img.convertToFormat(QImage::Format_ARGB32);
    if (i.height() == 32) {
        // Old 64 by 32 skins: put them into the 64 by 64 layout (the game mirrors the right arm and leg).
        QImage full(64, 64, QImage::Format_ARGB32);
        full.fill(Qt::transparent);
        QPainter p(&full);
        p.drawImage(0, 0, i);
        p.end();
        i = full;
    }
    m_img = i.copy(0, 0, 64, 64);
    update();
    emit changed();
}

void SkinCanvas::setOutlines(bool on)
{
    m_outlines = on;
    update();
}

QRect SkinCanvas::canvasRect() const
{
    const int cell = qMax(1, qMin(width(), height()) / 64);
    return { (width() - cell * 64) / 2, (height() - cell * 64) / 2, cell * 64, cell * 64 };
}

QPoint SkinCanvas::toPixel(const QPointF& p) const
{
    const QRect r = canvasRect();
    const int cell = r.width() / 64;
    const QPoint px(int((p.x() - r.left()) / cell), int((p.y() - r.top()) / cell));
    return QRect(0, 0, 64, 64).contains(px) ? px : QPoint(-1, -1);
}

void SkinCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect r = canvasRect();
    const int cell = r.width() / 64;
    // Grey checks show see-through pixels.
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            const QRect c(r.left() + x * cell, r.top() + y * cell, cell, cell);
            p.fillRect(c, ((x / 2 + y / 2) % 2) ? QColor(58, 58, 62) : QColor(72, 72, 76));
        }
    p.drawImage(r, m_img);
    if (cell >= 6) {
        p.setPen(QColor(0, 0, 0, 40));
        for (int i = 0; i <= 64; i++) {
            p.drawLine(r.left() + i * cell, r.top(), r.left() + i * cell, r.bottom());
            p.drawLine(r.left(), r.top() + i * cell, r.right(), r.top() + i * cell);
        }
    }
    if (m_outlines) {
        for (const auto& b : kBoxes) {
            QPen pen(b.overlay ? QColor(120, 190, 255, 170) : QColor(255, 150, 70, 200));
            pen.setWidth(1);
            if (b.overlay)
                pen.setStyle(Qt::DashLine);
            p.setPen(pen);
            for (int f = 0; f < 6; f++) {
                const QRect fr = face(b, f);
                p.drawRect(r.left() + fr.left() * cell, r.top() + fr.top() * cell, fr.width() * cell - 1, fr.height() * cell - 1);
            }
        }
    }
    if (m_hover.x() >= 0) {
        p.setPen(QPen(Qt::white, 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(r.left() + m_hover.x() * cell, r.top() + m_hover.y() * cell, cell - 1, cell - 1);
    }
}

void SkinCanvas::pushUndo()
{
    m_undo.push_back(m_img);
    if (m_undo.size() > 60)
        m_undo.pop_front();
}

void SkinCanvas::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.push_back(m_img);
    m_img = m_undo.takeLast();
    update();
    emit changed();
}

void SkinCanvas::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.push_back(m_img);
    m_img = m_redo.takeLast();
    update();
    emit changed();
}

void SkinCanvas::plot(QPoint px, QRgb c)
{
    m_img.setPixel(px, c);
    if (!m_mirror)
        return;
    int box, f;
    if (!findFace(px, &box, &f))
        return;
    for (const auto& pair : kMirror) {
        const int other = pair[0] == box ? pair[1] : (pair[1] == box ? pair[0] : -1);
        if (other < 0)
            continue;
        static const int faceMap[] = { 0, 1, 4, 3, 2, 5 };
        const QRect from = face(kBoxes[box], f), to = face(kBoxes[other], faceMap[f]);
        const int lx = px.x() - from.left(), ly = px.y() - from.top();
        m_img.setPixel(to.left() + (to.width() - 1 - lx), to.top() + ly, c);
    }
}

void SkinCanvas::apply(QPoint px, bool first)
{
    if (px.x() < 0)
        return;
    switch (m_tool) {
        case Picker:
            if (first) {
                const QColor c = m_img.pixelColor(px);
                if (c.alpha() > 0) {
                    m_color = c;
                    emit colorPicked(c);
                }
            }
            return;
        case Fill: {
            if (!first)
                return;
            int box, f;
            if (!findFace(px, &box, &f))
                return;
            const QRect area = face(kBoxes[box], f);
            const QRgb from = m_img.pixel(px), to = m_color.rgba();
            if (from == to)
                return;
            pushUndo();
            m_redo.clear();
            // Fills the touching pixels of the same colour on this face of the model.
            QVector<QPoint> todo{ px };
            while (!todo.isEmpty()) {
                const QPoint q = todo.takeLast();
                if (!area.contains(q) || m_img.pixel(q) != from)
                    continue;
                plot(q, to);
                todo << q + QPoint(1, 0) << q - QPoint(1, 0) << q + QPoint(0, 1) << q - QPoint(0, 1);
            }
            break;
        }
        case Pencil:
        case Eraser:
            if (first) {
                pushUndo();
                m_redo.clear();
            }
            plot(px, m_tool == Eraser ? qRgba(0, 0, 0, 0) : m_color.rgba());
            break;
    }
    update();
    emit changed();
}

void SkinCanvas::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::RightButton) {
        // Right click picks a colour, whatever the tool.
        const QPoint px = toPixel(e->position());
        if (px.x() >= 0 && m_img.pixelColor(px).alpha() > 0) {
            m_color = m_img.pixelColor(px);
            emit colorPicked(m_color);
        }
        return;
    }
    m_drawing = true;
    apply(toPixel(e->position()), true);
}

void SkinCanvas::mouseMoveEvent(QMouseEvent* e)
{
    const QPoint px = toPixel(e->position());
    if (px != m_hover) {
        m_hover = px;
        int box, f;
        emit hovered(px.x() >= 0 && findFace(px, &box, &f)
                         ? QStringLiteral("%1, %2").arg(tr(kBoxes[box].name), tr(kFaceNames[f]))
                         : QString());
        update();
    }
    if (m_drawing && (m_tool == Pencil || m_tool == Eraser))
        apply(px, false);
}

void SkinCanvas::mouseReleaseEvent(QMouseEvent*)
{
    m_drawing = false;
}

void SkinCanvas::leaveEvent(QEvent*)
{
    m_hover = { -1, -1 };
    emit hovered({});
    update();
}

// ---- Dialog -------------------------------------------------------------------------------------

SkinCreatorDialog::SkinCreatorDialog(QWidget* parent, const QImage& start, bool slim, const QString& useLabel)
    : QDialog(parent), m_original(start)
{
    setWindowTitle(tr("Skin creator"));
    setWindowModality(Qt::WindowModal);
    resize(1120, 680);
    s_slim = slim;
    m_tmp = new QTemporaryDir;

    auto* root = new QHBoxLayout(this);
    root->setSpacing(14);

    // Tools
    auto* tools = new QVBoxLayout;
    tools->setSpacing(8);
    auto* toolGroup = new QButtonGroup(this);
    const QPair<QString, SkinCanvas::Tool> toolList[] = { { tr("Pencil"), SkinCanvas::Pencil },
                                                          { tr("Eraser"), SkinCanvas::Eraser },
                                                          { tr("Fill"), SkinCanvas::Fill },
                                                          { tr("Pick colour"), SkinCanvas::Picker } };
    m_canvas = new SkinCanvas(this);
    for (const auto& [label, tool] : toolList) {
        auto* b = new QToolButton(this);
        b->setText(label);
        b->setCheckable(true);
        b->setToolButtonStyle(Qt::ToolButtonTextOnly);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        toolGroup->addButton(b);
        connect(b, &QToolButton::clicked, this, [this, t = tool] { m_canvas->setTool(t); });
        if (tool == SkinCanvas::Pencil)
            b->setChecked(true);
        tools->addWidget(b);
    }
    tools->addSpacing(6);
    tools->addWidget(new QLabel(tr("Colour"), this));
    m_swatch = new QPushButton(this);
    m_swatch->setMinimumHeight(30);
    connect(m_swatch, &QPushButton::clicked, this, [this] {
        const QColor c = QColorDialog::getColor(m_canvas->color(), this, tr("Pick a colour"), QColorDialog::ShowAlphaChannel);
        if (c.isValid())
            setSwatch(c);
    });
    tools->addWidget(m_swatch);
    auto* swatches = new QGridLayout;
    swatches->setSpacing(4);
    const QColor presets[] = { QColor(244, 204, 170), QColor(214, 160, 120), QColor(164, 108, 72), QColor(98, 62, 40),
                               QColor(30, 26, 24),    QColor(120, 72, 36),   QColor(222, 186, 92), QColor(200, 70, 40),
                               QColor(222, 120, 40),  QColor(60, 120, 200),  QColor(40, 150, 90),  QColor(120, 70, 170),
                               QColor(230, 230, 230), QColor(130, 130, 136), QColor(50, 50, 56),   QColor(20, 60, 110) };
    for (int i = 0; i < int(std::size(presets)); i++) {
        auto* b = new QPushButton(this);
        b->setFixedSize(26, 26);
        b->setStyleSheet(QStringLiteral("background:%1;border:1px solid #222;border-radius:4px;").arg(presets[i].name()));
        b->setToolTip(presets[i].name());
        connect(b, &QPushButton::clicked, this, [this, c = presets[i]] { setSwatch(c); });
        swatches->addWidget(b, i / 4, i % 4);
    }
    tools->addLayout(swatches);
    tools->addSpacing(6);
    auto* outlines = new QCheckBox(tr("Show the model's parts"), this);
    outlines->setChecked(true);
    outlines->setToolTip(tr("Orange: the body. Blue dashes: the outer layer (hat, jacket, sleeves, pants)."));
    connect(outlines, &QCheckBox::toggled, m_canvas, &SkinCanvas::setOutlines);
    tools->addWidget(outlines);
    auto* mirror = new QCheckBox(tr("Paint both arms and legs"), this);
    connect(mirror, &QCheckBox::toggled, m_canvas, &SkinCanvas::setMirror);
    tools->addWidget(mirror);
    m_slim = new QCheckBox(tr("Slim arms (3 pixels)"), this);
    m_slim->setChecked(slim);
    connect(m_slim, &QCheckBox::toggled, this, [this](bool on) {
        s_slim = on;
        m_canvas->update();
        updatePreview();
    });
    tools->addWidget(m_slim);
    tools->addSpacing(6);
    auto* undoRow = new QHBoxLayout;
    auto* undo = new QPushButton(tr("Undo"), this);
    undo->setShortcut(QKeySequence::Undo);
    connect(undo, &QPushButton::clicked, m_canvas, &SkinCanvas::undo);
    auto* redo = new QPushButton(tr("Redo"), this);
    redo->setShortcut(QKeySequence::Redo);
    connect(redo, &QPushButton::clicked, m_canvas, &SkinCanvas::redo);
    undoRow->addWidget(undo);
    undoRow->addWidget(redo);
    tools->addLayout(undoRow);
    tools->addSpacing(6);
    tools->addWidget(new QLabel(tr("Start from"), this));
    m_start = new QComboBox(this);
    if (!start.isNull())
        m_start->addItem(tr("Your current skin"), 0);
    m_start->addItem(tr("Ember base: short hair"), 1);
    m_start->addItem(tr("Ember base: hoodie"), 2);
    m_start->addItem(tr("Empty"), 3);
    tools->addWidget(m_start);
    auto* restart = new QPushButton(tr("Start over with this"), this);
    connect(restart, &QPushButton::clicked, this, [this] { loadStart(m_start->currentData().toInt(), true); });
    tools->addWidget(restart);
    tools->addStretch();
    auto* help = new QLabel(tr("Right click picks a colour. Undo with Ctrl+Z."), this);
    help->setWordWrap(true);
    tools->addWidget(help);

    auto* toolBox = new QWidget(this);
    toolBox->setLayout(tools);
    toolBox->setFixedWidth(200);
    root->addWidget(toolBox);
    root->addWidget(m_canvas, 3);

    // Preview
    auto* side = new QVBoxLayout;
    if (SkinOpenGLWindow::hasOpenGL()) {
        m_preview = new SkinOpenGLWindow(this, palette().color(QPalette::Normal, QPalette::Base));
        auto* box = QWidget::createWindowContainer(m_preview, this);
        box->setMinimumSize(260, 360);
        side->addWidget(box, 1);
    } else {
        m_flatPreview = new QLabel(this);
        m_flatPreview->setAlignment(Qt::AlignCenter);
        m_flatPreview->setMinimumSize(260, 360);
        side->addWidget(m_flatPreview, 1);
    }
    m_where = new QLabel(this);
    m_where->setAlignment(Qt::AlignCenter);
    side->addWidget(m_where);
    auto* buttons = new QDialogButtonBox(this);
    auto* save = buttons->addButton(tr("Save as PNG..."), QDialogButtonBox::ActionRole);
    connect(save, &QPushButton::clicked, this, &SkinCreatorDialog::savePng);
    if (!useLabel.isEmpty()) {
        auto* use = buttons->addButton(useLabel, QDialogButtonBox::AcceptRole);
        use->setDefault(true);
    }
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    side->addWidget(buttons);
    root->addLayout(side, 2);

    connect(m_canvas, &SkinCanvas::changed, this, &SkinCreatorDialog::updatePreview);
    connect(m_canvas, &SkinCanvas::colorPicked, this, &SkinCreatorDialog::setSwatch);
    connect(m_canvas, &SkinCanvas::hovered, m_where, &QLabel::setText);

    setSwatch(QColor(200, 70, 40));
    loadStart(m_start->itemData(0).toInt(), false);
}

SkinCreatorDialog::~SkinCreatorDialog()
{
    delete m_preview;
    delete m_tmp;
}

QImage SkinCreatorDialog::result() const
{
    return m_canvas->image();
}

bool SkinCreatorDialog::slim() const
{
    return m_slim->isChecked();
}

void SkinCreatorDialog::setSwatch(const QColor& c)
{
    m_canvas->setColor(c);
    m_swatch->setText(c.name());
    m_swatch->setStyleSheet(QStringLiteral("background:%1;color:%2;border-radius:4px;")
                                .arg(c.name(), c.lightness() > 140 ? "#111" : "#eee"));
}

void SkinCreatorDialog::loadStart(int index, bool keepUndo)
{
    QImage img;
    switch (index) {
        case 0:
            img = m_original;
            break;
        case 1:
            img = baseSkin(0, QColor(214, 160, 120), QColor(70, 44, 30), QColor(200, 70, 40), QColor(44, 56, 88));
            break;
        case 2:
            img = baseSkin(1, QColor(214, 160, 120), QColor(30, 26, 24), QColor(60, 64, 72), QColor(36, 40, 48));
            break;
        default:
            img = baseSkin(2, {}, {}, {}, {});
            break;
    }
    m_canvas->setImage(img, keepUndo);
}

void SkinCreatorDialog::updatePreview()
{
    if (!m_tmp->isValid())
        return;
    const QString path = m_tmp->filePath("preview.png");
    m_canvas->image().save(path, "PNG");
    m_skin = SkinModel(path);
    m_skin.setModel(m_slim->isChecked() ? SkinModel::SLIM : SkinModel::CLASSIC);
    if (m_preview)
        m_preview->updateScene(&m_skin);
    else if (m_flatPreview)
        m_flatPreview->setPixmap(QPixmap::fromImage(m_skin.getPreview()).scaled(240, 240, Qt::KeepAspectRatio, Qt::FastTransformation));
}

void SkinCreatorDialog::savePng()
{
    const QString start = QDir(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)).filePath("ember-skin.png");
    const QString file = QFileDialog::getSaveFileName(this, tr("Save skin"), start, tr("Skin pictures (*.png)"));
    if (file.isEmpty())
        return;
    if (!m_canvas->image().save(file, "PNG"))
        QMessageBox::warning(this, tr("Couldn't save"), tr("Ember couldn't save the skin there."));
}

}  // namespace ember
