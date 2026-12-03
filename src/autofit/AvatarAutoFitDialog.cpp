#include "AvatarAutoFitDialog.h"

#include "PhotoLandmarkWidget.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QSaveFile>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {

QDoubleSpinBox *makeMeasurementSpinBox(QWidget *parent, double maximum,
                                        const QString &suffix)
{
    auto *spin = new QDoubleSpinBox(parent);
    spin->setRange(0.0, maximum);
    spin->setDecimals(1);
    spin->setSingleStep(0.5);
    spin->setSpecialValueText(QObject::tr("Not provided"));
    spin->setSuffix(suffix);
    spin->setValue(0.0);
    return spin;
}

QJsonObject serializeLandmarks(
    const makeskin::autofit::PhotoLandmarkWidget *widget,
    bool includePhotoPath)
{
    QJsonObject result;
    if (includePhotoPath && !widget->imagePath().isEmpty())
        result.insert("photoPath", widget->imagePath());

    const QSize imageSize = widget->imagePixelSize();
    result.insert("imageWidth", imageSize.width());
    result.insert("imageHeight", imageSize.height());

    QJsonObject points;
    const auto landmarks = widget->normalizedLandmarks();
    for (auto it = landmarks.cbegin(); it != landmarks.cend(); ++it) {
        QJsonArray point;
        point.append(it.value().x());
        point.append(it.value().y());
        points.insert(it.key(), point);
    }
    result.insert("landmarksNormalized", points);
    return result;
}

} // namespace

AvatarAutoFitDialog::AvatarAutoFitDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Offline Avatar Auto-Fit"));
    resize(1120, 820);

    auto *measurements = new QWidget(this);
    auto *form = new QFormLayout(measurements);
    m_heightCm = makeMeasurementSpinBox(this, 250.0, tr(" cm"));
    m_heightCm->setMinimum(80.0);
    m_weightKg = makeMeasurementSpinBox(this, 350.0, tr(" kg"));
    m_weightKg->setMinimum(20.0);
    m_chestCm = makeMeasurementSpinBox(this, 250.0, tr(" cm"));
    m_waistCm = makeMeasurementSpinBox(this, 250.0, tr(" cm"));
    m_hipCm = makeMeasurementSpinBox(this, 250.0, tr(" cm"));
    form->addRow(tr("Height (required):"), m_heightCm);
    form->addRow(tr("Weight (required):"), m_weightKg);
    form->addRow(tr("Chest circumference (optional):"), m_chestCm);
    form->addRow(tr("Waist circumference (optional):"), m_waistCm);
    form->addRow(tr("Hip circumference (optional):"), m_hipCm);

    m_tabs = new QTabWidget(this);
    m_frontBody = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_frontBody->setLandmarkNames({
        tr("Top of head"), tr("Chin"), tr("Neck base"),
        tr("Left shoulder"), tr("Right shoulder"),
        tr("Left armpit"), tr("Right armpit"),
        tr("Left waist"), tr("Right waist"),
        tr("Left hip"), tr("Right hip"),
        tr("Left knee"), tr("Right knee"),
        tr("Left ankle"), tr("Right ankle"), tr("Floor")
    });
    m_sideBody = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_sideBody->setLandmarkNames({
        tr("Top of head"), tr("Chin"), tr("Neck base"),
        tr("Shoulder front"), tr("Shoulder back"),
        tr("Chest front"), tr("Chest back"),
        tr("Abdomen front"), tr("Abdomen back"),
        tr("Hip front"), tr("Hip back"),
        tr("Glute back"), tr("Knee"), tr("Ankle"), tr("Floor")
    });
    m_frontFace = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_frontFace->setLandmarkNames({
        tr("Forehead top"), tr("Chin"),
        tr("Left cheek edge"), tr("Right cheek edge"),
        tr("Left inner eye corner"), tr("Left outer eye corner"),
        tr("Right inner eye corner"), tr("Right outer eye corner"),
        tr("Left nose wing"), tr("Right nose wing"), tr("Nose tip"),
        tr("Left mouth corner"), tr("Right mouth corner"),
        tr("Upper lip"), tr("Lower lip"),
        tr("Left jaw corner"), tr("Right jaw corner")
    });
    m_sideFace = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_sideFace->setLandmarkNames({
        tr("Forehead"), tr("Nose bridge"), tr("Nose tip"),
        tr("Upper lip"), tr("Lower lip"), tr("Chin"), tr("Ear reference")
    });

    m_tabs->addTab(m_frontBody, tr("Front body"));
    m_tabs->addTab(m_sideBody, tr("Side body"));
    m_tabs->addTab(m_frontFace, tr("Front face"));
    m_tabs->addTab(m_sideFace, tr("Side face"));

    m_includePhotoPaths = new QCheckBox(
        tr("Include local photo paths in the saved profile"), this);
    m_includePhotoPaths->setChecked(false);
    m_status = new QLabel(
        tr("Local-only mode. Mark points manually. The profile stores normalized image coordinates; "
           "automatic landmark detection and morph application are not included in this phase."),
        this);
    m_status->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::accepted,
            this, &AvatarAutoFitDialog::saveMeasurementProfile);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(measurements);
    layout->addWidget(m_tabs, 1);
    layout->addWidget(m_includePhotoPaths);
    layout->addWidget(m_status);
    layout->addWidget(buttons);
    setLayout(layout);
}

void AvatarAutoFitDialog::saveMeasurementProfile()
{
    if (m_heightCm->value() <= 0.0 || m_weightKg->value() <= 0.0) {
        QMessageBox::warning(this, tr("Missing measurements"),
                             tr("Enter both height and weight before saving."));
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this, tr("Save Avatar Measurement Profile"), QString(),
        tr("Avatar Fit Profile (*.json)"));
    if (path.isEmpty())
        return;

    QJsonObject root;
    root.insert("schemaVersion", 1);
    root.insert("mode", "offline-manual-landmarks");
    root.insert("heightCm", m_heightCm->value());
    root.insert("weightKg", m_weightKg->value());

    QJsonObject circumferences;
    if (m_chestCm->value() > 0.0) circumferences.insert("chestCm", m_chestCm->value());
    if (m_waistCm->value() > 0.0) circumferences.insert("waistCm", m_waistCm->value());
    if (m_hipCm->value() > 0.0) circumferences.insert("hipCm", m_hipCm->value());
    root.insert("circumferences", circumferences);

    const bool includePaths = m_includePhotoPaths->isChecked();
    QJsonObject photos;
    photos.insert("frontBody", serializeLandmarks(m_frontBody, includePaths));
    photos.insert("sideBody", serializeLandmarks(m_sideBody, includePaths));
    photos.insert("frontFace", serializeLandmarks(m_frontFace, includePaths));
    photos.insert("sideFace", serializeLandmarks(m_sideFace, includePaths));
    root.insert("photos", photos);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        QMessageBox::warning(this, tr("Cannot save profile"), file.errorString());
        return;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        QMessageBox::warning(this, tr("Cannot save profile"), file.errorString());
        return;
    }
    m_status->setText(tr("Measurement profile saved. Morph matching will be applied in a later phase."));
}
