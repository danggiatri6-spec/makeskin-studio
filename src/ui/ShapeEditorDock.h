#pragma once

#include <QDockWidget>
#include <QString>
#include <QList>
#include <QHash>
#include <QJsonObject>
#include <QHash>
#include "material/AvatarStyleProfile.h"
#include "material/MacroTargetStack.h"

class QSlider;
class QComboBox;
class QPushButton;

class QLabel;
class Preview3D;
class QVBoxLayout;

class ShapeEditorDock final : public QDockWidget
{
    Q_OBJECT
public:
    explicit ShapeEditorDock(Preview3D *preview, const QString &assetRoot,
                             QWidget *parent = nullptr);
    void setMeshLoaded(bool loaded);

private:
    bool buildFromMetadata();
    QString findTarget(const QString &targetName) const;
    void setControlsEnabled(bool enabled);
    void applyMacroPhenotype();
    void loadStyleProfiles(const QString &assetRoot);
    void updateStyleStatus();

    Preview3D *m_preview = nullptr;
    QString m_targetRoot;
    QHash<QString, QString> m_targetFiles;
    QJsonObject m_macroConfig;
    QHash<QString, QSlider *> m_macroSliders;
    QList<QPushButton *> m_cameraButtons;
    makeskin::MacroPhenotype m_phenotype;
    bool m_meshLoaded = false;
    QLabel *m_status = nullptr;
    QLabel *m_styleStatus = nullptr;
    QComboBox *m_styleSelector = nullptr;
    QHash<QString, makeskin::AvatarStyleProfile> m_styleProfiles;
    QString m_activeStyleId;
    QVBoxLayout *m_layout = nullptr;
    struct Control {
        QString id;
        QString lowPath;
        QString highPath;
        QString label;
        QSlider *slider = nullptr;
        bool loaded = false;
        bool oneSided = false;
    };
    QList<Control> m_controls;
};
