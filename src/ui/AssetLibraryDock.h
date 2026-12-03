#pragma once

#include <QDockWidget>
#include <QString>

class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

class AssetLibraryDock final : public QDockWidget
{
    Q_OBJECT
public:
    explicit AssetLibraryDock(const QString &assetRoot, QWidget *parent = nullptr);

public slots:
    // Synchronize the visible checkbox with a resource that is actually active.
    void setAssetActive(const QString &path, const QString &kind, bool active);

signals:
    void assetActivated(const QString &path, const QString &kind);
    void assetToggled(const QString &path, const QString &kind, bool active);

private:
    void scanAssets();
    void filterItems(const QString &query);

    QString m_assetRoot;
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_status = nullptr;
    QString m_activeSkinPath;
    QString m_activeSkinKind;
    QString m_activeModelPath;
};
