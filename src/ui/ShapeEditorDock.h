#pragma once

#include <QDockWidget>
#include <QString>
#include <QList>
#include <QHash>

class QSlider;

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

    Preview3D *m_preview = nullptr;
    QString m_targetRoot;
    QHash<QString, QString> m_targetFiles;
    QLabel *m_status = nullptr;
    QVBoxLayout *m_layout = nullptr;
    struct Control {
        QString id;
        QString lowPath;
        QString highPath;
        QString label;
        QSlider *slider = nullptr;
        bool loaded = false;
    };
    QList<Control> m_controls;
};
