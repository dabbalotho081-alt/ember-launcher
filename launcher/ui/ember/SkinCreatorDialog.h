// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QDialog>
#include <QImage>
#include <QVector>
#include <QWidget>

#include "minecraft/skins/SkinModel.h"
#include "ui/dialogs/skins/draw/SkinOpenGLWindow.h"

class QLabel;
class QCheckBox;
class QComboBox;
class QPushButton;
class QButtonGroup;
class QTemporaryDir;

namespace ember {

// The 64 by 64 skin picture, drawn large so each pixel can be painted.
class SkinCanvas : public QWidget {
    Q_OBJECT
   public:
    enum Tool { Pencil, Eraser, Fill, Picker };
    explicit SkinCanvas(QWidget* parent);

    QImage image() const { return m_img; }
    void setImage(const QImage& img, bool keepUndo = false);
    void setTool(Tool t) { m_tool = t; }
    void setColor(const QColor& c) { m_color = c; }
    QColor color() const { return m_color; }
    void setOutlines(bool on);
    void setMirror(bool on) { m_mirror = on; }
    void undo();
    void redo();
    QSize sizeHint() const override { return { 64 * 9, 64 * 9 }; }

   signals:
    void changed();
    void colorPicked(QColor c);
    void hovered(QString where);

   protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;

   private:
    QPoint toPixel(const QPointF& p) const;
    QRect canvasRect() const;
    void apply(QPoint px, bool first);
    void plot(QPoint px, QRgb c);
    void pushUndo();

    QImage m_img;
    Tool m_tool = Pencil;
    QColor m_color = QColor(200, 70, 40);
    bool m_outlines = true;
    bool m_mirror = false;
    bool m_drawing = false;
    QPoint m_hover{ -1, -1 };
    QVector<QImage> m_undo;
    QVector<QImage> m_redo;
};

// Ember's simple skin creator: start from a ready base, paint, see it in 3D, then use it for your
// offline account or save it as a PNG (which you can also upload for a Microsoft account).
class SkinCreatorDialog : public QDialog, public SkinProvider {
    Q_OBJECT
   public:
    SkinCreatorDialog(QWidget* parent, const QImage& start, bool slim, const QString& useLabel);
    ~SkinCreatorDialog() override;

    QImage result() const;
    bool slim() const;

    SkinModel* getSelectedSkin() override { return m_skin.isValid() ? &m_skin : nullptr; }
    QHash<QString, QImage> capes() override { return {}; }

    // Ember's own starting skins (drawn by code, not copied from Minecraft's).
    static QImage baseSkin(int style, const QColor& skinTone, const QColor& hair, const QColor& shirt, const QColor& pants);

   private:
    void updatePreview();
    void setSwatch(const QColor& c);
    void loadStart(int index, bool keepUndo);
    void savePng();

    SkinCanvas* m_canvas = nullptr;
    SkinOpenGLWindow* m_preview = nullptr;
    QLabel* m_flatPreview = nullptr;
    QLabel* m_where = nullptr;
    QPushButton* m_swatch = nullptr;
    QComboBox* m_start = nullptr;
    QCheckBox* m_slim = nullptr;
    QImage m_original;
    QTemporaryDir* m_tmp = nullptr;
    SkinModel m_skin;
};

}  // namespace ember
