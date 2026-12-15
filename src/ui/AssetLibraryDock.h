#pragma once

#include <QDockWidget>
#include <QFutureWatcher>
#include <QVariant>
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

signals:
    void assetActivated(const QString &path, const QString &kind);

private:
    void scanAssets();
    void filterItems(const QString &query);

    QString m_assetRoot;
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_status = nullptr;
    QFutureWatcher<QVariantList> *m_scanWatcher = nullptr;
};
