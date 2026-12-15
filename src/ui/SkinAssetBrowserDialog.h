#pragma once

#include <QDialog>
#include <QFutureWatcher>
#include <QVariant>
#include <QString>

class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;

class SkinAssetBrowserDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit SkinAssetBrowserDialog(const QString& assetRoot, QWidget *parent = nullptr);
    QString selectedTexturePath() const;

private:
    void updateSelection(QListWidgetItem *item);

    QListWidget *m_list = nullptr;
    QLabel *m_details = nullptr;
    QString m_selectedTexture;
    int m_missingReferences = 0;
    QLabel *m_status = nullptr;
    QPushButton *m_applyButton = nullptr;
    QFutureWatcher<QVariantMap> *m_scanWatcher = nullptr;
};
