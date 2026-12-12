#pragma once

#include <QDockWidget>
#include <QString>
#include <QHash>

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
    void loadCatalogMetadata();
    void filterItems(const QString &query);

    QString m_assetRoot;
    QTreeWidget *m_tree = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_status = nullptr;
    QHash<QString, QString> m_licenseByPath;
    QHash<QString, QString> m_authorByPath;
    QHash<QString, QString> m_sourceByPath;
    QHash<QString, QString> m_compatibilityByPath;
};
