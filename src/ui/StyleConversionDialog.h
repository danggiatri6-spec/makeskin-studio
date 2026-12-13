#pragma once

#include <QDialog>
#include <QMap>
#include <memory>
#include <atomic>

class QComboBox;
class QLineEdit;
class QCheckBox;
class QSpinBox;
class QPushButton;
class QLabel;
class QListWidget;
class QThread;

class StyleConversionDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit StyleConversionDialog(QWidget *parent = nullptr);
    ~StyleConversionDialog() override;

private:
    void chooseSource();
    void chooseBatchManifest();
    void editSelectedBatchMask();
    void startBatchConversion();
    void chooseMap(const QString &channel);
    void chooseWorkflow();
    void chooseOutput();
    void startConversion();

    QLineEdit *m_source = nullptr;
    QLineEdit *m_regionMask = nullptr;
    QLineEdit *m_batchManifest = nullptr;
    QLabel *m_batchInfo = nullptr;
    QListWidget *m_batchQueue = nullptr;
    QLabel *m_sourcePreview = nullptr;
    QLabel *m_resultPreview = nullptr;
    QLineEdit *m_assetId = nullptr;
    QLineEdit *m_uvLayoutId = nullptr;
    QLineEdit *m_materialSlot = nullptr;
    QMap<QString, QLineEdit *> m_mapFields;
    QComboBox *m_category = nullptr;
    QSpinBox *m_strength = nullptr;
    QCheckBox *m_preserve = nullptr;
    QLineEdit *m_server = nullptr;
    QLineEdit *m_workflow = nullptr;
    QLineEdit *m_model = nullptr;
    QLineEdit *m_maskNode = nullptr;
    QLineEdit *m_output = nullptr;
    QPushButton *m_run = nullptr;
    QPushButton *m_cancelBatch = nullptr;
    QPushButton *m_editBatchMask = nullptr;
    std::shared_ptr<std::atomic_bool> m_batchCancel;
    QLabel *m_status = nullptr;
    QThread *m_worker = nullptr;
};
