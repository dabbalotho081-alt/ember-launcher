#pragma once

#include <QDialog>
#include <QString>

#include "minecraft/auth/MinecraftAccount.h"
#include "minecraft/skins/SkinModel.h"
#include "ui/dialogs/skins/draw/SkinOpenGLWindow.h"

class QLabel;
class QRadioButton;
class QPushButton;

namespace ember {

// Skins for offline accounts. They live only on this PC: Ember hands the picture to the
// Ember Client mod in the profile's config folder at launch, and the mod shows it on your own player.
namespace offlineskin {
QString pngPath(const QString& profileId);
bool has(const QString& profileId);
bool slim(const QString& profileId);
// Copies the account's skin into gameRoot/config for the mod, or removes it there when there is none.
void writeForLaunch(const QString& gameRoot, MinecraftAccountPtr account);
}  // namespace offlineskin

class OfflineSkinDialog : public QDialog, public SkinProvider {
    Q_OBJECT
   public:
    OfflineSkinDialog(QWidget* parent, MinecraftAccountPtr account);
    ~OfflineSkinDialog() override;

    SkinModel* getSelectedSkin() override;
    QHash<QString, QImage> capes() override { return {}; }

   private:
    void choose();
    void create();
    void fromDownloads();
    void fromPlayer();
    // Checks and saves a skin picture for this account; false (with a message) when it isn't a skin.
    bool useImage(const QImage& img, int slimGuess = -1);
    void remove();
    void setSlim(bool slim);
    void refresh();

    MinecraftAccountPtr m_account;
    QString m_id;
    SkinModel m_skin;
    bool m_hasSkin = false;
    SkinOpenGLWindow* m_preview = nullptr;
    QWidget* m_previewBox = nullptr;
    QLabel* m_previewLabel = nullptr;
    QLabel* m_status = nullptr;
    QRadioButton* m_classic = nullptr;
    QRadioButton* m_slim = nullptr;
    QPushButton* m_remove = nullptr;
};

}  // namespace ember
