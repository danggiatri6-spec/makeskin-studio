#pragma once

#include <QDockWidget>
#include <QStringList>

class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

class AssetLibraryDock final : public QDockWidget
{
    Q_OBJECT
public:
    explicit AssetLibraryDock(const QStringList &assetRoots, QWidget *parent = nullptr);

signals:
    void assetActivated(const QString &path, const QString &kind);

private:
    void scanAssets();
    void filterItems(const QString &query);
    void addResourceFolder();

    QStringList m_assetRoots;
    QStringList m_userRoots;
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_status = nullptr;
};
