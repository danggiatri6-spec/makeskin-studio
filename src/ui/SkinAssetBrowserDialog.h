#pragma once

#include <QDialog>
#include <QString>

class QLabel;
class QListWidget;
class QListWidgetItem;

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
};
