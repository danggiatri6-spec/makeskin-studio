#include "AvatarAutoFitDialog.h"

#include "PhotoLandmarkWidget.h"
#include "FaceLandmarkMeasurements.h"
#include "PhotoMeasurement.h"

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
#include <QStringList>
#include <QMessageBox>
#include <QSaveFile>
#include <QTabWidget>
#include <QVBoxLayout>

#include <optional>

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

void addDerivedRatio(
    QJsonObject &derived,
    const makeskin::autofit::PhotoLandmarkWidget *widget,
    const QString &outputKey,
    const QString &aKey, const QString &bKey,
    const QString &referenceAKey, const QString &referenceBKey)
{
    const auto points = widget->normalizedLandmarks();
    if (!points.contains(aKey) || !points.contains(bKey) ||
        !points.contains(referenceAKey) || !points.contains(referenceBKey))
        return;

    const QSize size = widget->imagePixelSize();
    if (size.width() <= 0 || size.height() <= 0)
        return;

    const auto point = [&points](const QString &key) {
        return makeskin::autofit::Point2D{
            points.value(key).x(), points.value(key).y()
        };
    };
    const auto ratio = makeskin::autofit::PhotoMeasurement::distanceRatio(
        point(aKey), point(bKey), point(referenceAKey), point(referenceBKey),
        size.width(), size.height());
    if (ratio)
        derived.insert(outputKey, *ratio);
}

QJsonObject serializeLandmarks(
    const makeskin::autofit::PhotoLandmarkWidget *widget,
    bool includePhotoPath,
    const QString &photoKind)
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

    QJsonObject derived;
    if (photoKind == "frontBody") {
        addDerivedRatio(derived, widget, "shoulderWidthOverBodyHeight",
                        "shoulder_left", "shoulder_right", "crown", "floor");
        addDerivedRatio(derived, widget, "waistWidthOverBodyHeight",
                        "waist_left", "waist_right", "crown", "floor");
        addDerivedRatio(derived, widget, "hipWidthOverBodyHeight",
                        "hip_left", "hip_right", "crown", "floor");
        addDerivedRatio(derived, widget, "torsoWidthOverBodyHeight",
                        "armpit_left", "armpit_right", "crown", "floor");
        addDerivedRatio(derived, widget, "shoulderToWaistRatio",
                        "shoulder_left", "shoulder_right", "waist_left", "waist_right");
        addDerivedRatio(derived, widget, "headHeightOverBodyHeight",
                        "crown", "chin", "crown", "floor");
    } else if (photoKind == "sideBody") {
        addDerivedRatio(derived, widget, "chestDepthOverBodyHeight",
                        "chest_front", "chest_back", "crown", "floor");
        addDerivedRatio(derived, widget, "abdomenDepthOverBodyHeight",
                        "abdomen_front", "abdomen_back", "crown", "floor");
        addDerivedRatio(derived, widget, "hipDepthOverBodyHeight",
                        "hip_front", "glute_back", "crown", "floor");
    } else if (photoKind == "frontFace") {
        addDerivedRatio(derived, widget, "faceWidthOverFaceHeight",
                        "cheek_left", "cheek_right", "forehead_top", "chin");
        addDerivedRatio(derived, widget, "interocularWidthOverFaceHeight",
                        "eye_left_inner", "eye_right_inner", "forehead_top", "chin");
        addDerivedRatio(derived, widget, "noseWidthOverFaceHeight",
                        "nose_wing_left", "nose_wing_right", "forehead_top", "chin");
        addDerivedRatio(derived, widget, "mouthWidthOverFaceHeight",
                        "mouth_left", "mouth_right", "forehead_top", "chin");
    } else if (photoKind == "sideFace") {
        addDerivedRatio(derived, widget, "noseProjectionOverFaceHeight",
                        "forehead", "nose_tip", "forehead", "chin");
        addDerivedRatio(derived, widget, "chinProjectionOverFaceHeight",
                        "ear_reference", "chin", "forehead", "chin");
    }
    result.insert("derivedRatios", derived);
    return result;
}


QString formatRatioPercent(const QJsonObject &derived, const QString &key)
{
    if (!derived.contains(key) || !derived.value(key).isDouble())
        return QObject::tr("—");
    return QString("%1%").arg(derived.value(key).toDouble() * 100.0, 0, 'f', 1);
}

QJsonObject bodyDerivedFor(
    const makeskin::autofit::PhotoLandmarkWidget *widget,
    const QString &kind)
{
    QJsonObject result;
    if (kind == "frontBody") {
        addDerivedRatio(result, widget, "shoulderWidthOverBodyHeight",
                        "shoulder_left", "shoulder_right", "crown", "floor");
        addDerivedRatio(result, widget, "torsoWidthOverBodyHeight",
                        "armpit_left", "armpit_right", "crown", "floor");
        addDerivedRatio(result, widget, "waistWidthOverBodyHeight",
                        "waist_left", "waist_right", "crown", "floor");
        addDerivedRatio(result, widget, "hipWidthOverBodyHeight",
                        "hip_left", "hip_right", "crown", "floor");
        addDerivedRatio(result, widget, "shoulderToWaistRatio",
                        "shoulder_left", "shoulder_right", "waist_left", "waist_right");
    } else if (kind == "sideBody") {
        addDerivedRatio(result, widget, "chestDepthOverBodyHeight",
                        "chest_front", "chest_back", "crown", "floor");
        addDerivedRatio(result, widget, "abdomenDepthOverBodyHeight",
                        "abdomen_front", "abdomen_back", "crown", "floor");
        addDerivedRatio(result, widget, "hipDepthOverBodyHeight",
                        "hip_front", "glute_back", "crown", "floor");
    }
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
    m_frontBody->setLandmarkDefinitions({
        {"crown", tr("Top of head")}, {"chin", tr("Chin")}, {"neck_base", tr("Neck base")},
        {"shoulder_left", tr("Left shoulder")}, {"shoulder_right", tr("Right shoulder")},
        {"armpit_left", tr("Left armpit")}, {"armpit_right", tr("Right armpit")},
        {"waist_left", tr("Left waist")}, {"waist_right", tr("Right waist")},
        {"hip_left", tr("Left hip")}, {"hip_right", tr("Right hip")},
        {"knee_left", tr("Left knee")}, {"knee_right", tr("Right knee")},
        {"ankle_left", tr("Left ankle")}, {"ankle_right", tr("Right ankle")},
        {"floor", tr("Floor")}
    });
    m_sideBody = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_sideBody->setLandmarkDefinitions({
        {"crown", tr("Top of head")}, {"chin", tr("Chin")}, {"neck_base", tr("Neck base")},
        {"shoulder_front", tr("Shoulder front")}, {"shoulder_back", tr("Shoulder back")},
        {"chest_front", tr("Chest front")}, {"chest_back", tr("Chest back")},
        {"abdomen_front", tr("Abdomen front")}, {"abdomen_back", tr("Abdomen back")},
        {"hip_front", tr("Hip front")}, {"hip_back", tr("Hip back")},
        {"glute_back", tr("Glute back")}, {"knee", tr("Knee")},
        {"ankle", tr("Ankle")}, {"floor", tr("Floor")}
    });
    m_frontFace = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_frontFace->setLandmarkDefinitions({
        {"forehead_top", tr("Forehead top")}, {"chin", tr("Chin")},
        {"cheek_left", tr("Left cheek edge")}, {"cheek_right", tr("Right cheek edge")},
        {"eye_left_inner", tr("Left inner eye corner")}, {"eye_left_outer", tr("Left outer eye corner")},
        {"eye_right_inner", tr("Right inner eye corner")}, {"eye_right_outer", tr("Right outer eye corner")},
        {"nose_wing_left", tr("Left nose wing")}, {"nose_wing_right", tr("Right nose wing")},
        {"nose_tip", tr("Nose tip")}, {"nose_base", tr("Nose base / philtrum start")},
        {"mouth_left", tr("Left mouth corner")}, {"mouth_right", tr("Right mouth corner")},
        {"upper_lip", tr("Upper lip")}, {"lower_lip", tr("Lower lip")},
        {"jaw_left", tr("Left jaw corner")}, {"jaw_right", tr("Right jaw corner")}
    });
    m_sideFace = new makeskin::autofit::PhotoLandmarkWidget(m_tabs);
    m_sideFace->setLandmarkDefinitions({
        {"forehead", tr("Forehead")}, {"nose_bridge", tr("Nose bridge")},
        {"nose_tip", tr("Nose tip")}, {"upper_lip", tr("Upper lip")},
        {"lower_lip", tr("Lower lip")}, {"chin", tr("Chin")},
        {"ear_reference", tr("Ear reference")}
    });

    m_faceMetrics = new QLabel(
        tr("Face proportions will appear after the required front-face points are marked."), this);
    m_faceMetrics->setWordWrap(true);
    m_bodyMetrics = new QLabel(
        tr("Body proportions will appear after the corresponding front/side landmarks are marked. "
           "Weight is contextual information only; it is not converted directly into body shape."),
        this);
    m_bodyMetrics->setWordWrap(true);
    connect(m_frontFace, &makeskin::autofit::PhotoLandmarkWidget::landmarksChanged,
            this, &AvatarAutoFitDialog::updateFaceMeasurements);
    connect(m_frontBody, &makeskin::autofit::PhotoLandmarkWidget::landmarksChanged,
            this, &AvatarAutoFitDialog::updateBodyMeasurements);
    connect(m_sideBody, &makeskin::autofit::PhotoLandmarkWidget::landmarksChanged,
            this, &AvatarAutoFitDialog::updateBodyMeasurements);
    connect(m_heightCm, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, &AvatarAutoFitDialog::updateBodyMeasurements);
    connect(m_weightKg, qOverload<double>(&QDoubleSpinBox::valueChanged),
            this, &AvatarAutoFitDialog::updateBodyMeasurements);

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
    layout->addWidget(m_bodyMetrics);
    layout->addWidget(m_faceMetrics);
    layout->addWidget(m_includePhotoPaths);
    layout->addWidget(m_status);
    layout->addWidget(buttons);
    setLayout(layout);
}



void AvatarAutoFitDialog::updateBodyMeasurements()
{
    const QJsonObject front = bodyDerivedFor(m_frontBody, "frontBody");
    const QJsonObject side = bodyDerivedFor(m_sideBody, "sideBody");
    QStringList lines{tr("Measured body proportions (reference only):")};
    const QList<QPair<QString, QString>> frontLabels{
        {"shoulderWidthOverBodyHeight", tr("Shoulder width / body height")},
        {"torsoWidthOverBodyHeight", tr("Torso width / body height")},
        {"waistWidthOverBodyHeight", tr("Waist width / body height")},
        {"hipWidthOverBodyHeight", tr("Hip width / body height")},
        {"shoulderToWaistRatio", tr("Shoulder width / waist width")}
    };
    const QList<QPair<QString, QString>> sideLabels{
        {"chestDepthOverBodyHeight", tr("Chest depth / body height")},
        {"abdomenDepthOverBodyHeight", tr("Abdomen depth / body height")},
        {"hipDepthOverBodyHeight", tr("Hip depth / body height")}
    };
    for (const auto &entry : frontLabels) {
        if (front.contains(entry.first))
            lines.append(QString("%1: %2").arg(entry.second,
                                                formatRatioPercent(front, entry.first)));
    }
    for (const auto &entry : sideLabels) {
        if (side.contains(entry.first))
            lines.append(QString("%1: %2").arg(entry.second,
                                                formatRatioPercent(side, entry.first)));
    }
    if (m_heightCm->value() > 0.0 && m_weightKg->value() > 0.0) {
        const double heightM = m_heightCm->value() / 100.0;
        const double bmi = m_weightKg->value() / (heightM * heightM);
        lines.append(tr("BMI (context only, not a morph control): %1").arg(bmi, 0, 'f', 1));
    }
    if (lines.size() == 1)
        lines.append(tr("Mark crown, floor, and the width/depth landmarks to calculate proportions."));
    m_bodyMetrics->setText(lines.join("\n"));
}

void AvatarAutoFitDialog::updateFaceMeasurements()
{
    const auto metrics = makeskin::autofit::FaceLandmarkMeasurements::fromFrontPhoto(
        m_frontFace->normalizedLandmarks(), m_frontFace->imagePixelSize());
    if (metrics.isEmpty()) {
        m_faceMetrics->setText(tr("Mark the forehead, chin and cheek/eye/nose/mouth points to calculate face proportions."));
        return;
    }

    const QList<QPair<QString, QString>> labels{
        {"face_width_over_height", tr("Face width / height")},
        {"forehead_height_over_face_height", tr("Forehead height / face height")},
        {"eye_spacing_over_face_width", tr("Eye spacing / face width")},
        {"eye_width_over_face_height", tr("Eye width / face height")},
        {"eye_corner_tilt_degrees", tr("Average eye-corner tilt")},
        {"nose_width_over_face_height", tr("Nose width / face height")},
        {"mouth_width_over_face_height", tr("Mouth width / face height")},
        {"lip_thickness_over_face_height", tr("Lip thickness / face height")},
        {"philtrum_length_over_face_height", tr("Philtrum length / face height")},
        {"jaw_width_over_face_width", tr("Jaw width / face width")}
    };
    QStringList lines{tr("Measured front-face proportions (reference only):")};
    for (const auto &entry : labels) {
        if (!metrics.contains(entry.first))
            continue;
        const double value = metrics.value(entry.first);
        if (entry.first == "eye_corner_tilt_degrees")
            lines.append(QString("%1: %2°").arg(entry.second).arg(value, 0, 'f', 1));
        else
            lines.append(QString("%1: %2%").arg(entry.second).arg(value * 100.0, 0, 'f', 1));
    }
    m_faceMetrics->setText(lines.join("\n"));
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
    root.insert("faceMeasurementUnits", "dimensionless-ratios-and-degrees");
    root.insert("mode", "offline-manual-landmarks");
    root.insert("heightCm", m_heightCm->value());
    root.insert("weightKg", m_weightKg->value());
    const double heightM = m_heightCm->value() / 100.0;
    root.insert("bmiContextOnly", m_weightKg->value() / (heightM * heightM));

    QJsonObject circumferences;
    if (m_chestCm->value() > 0.0) circumferences.insert("chestCm", m_chestCm->value());
    if (m_waistCm->value() > 0.0) circumferences.insert("waistCm", m_waistCm->value());
    if (m_hipCm->value() > 0.0) circumferences.insert("hipCm", m_hipCm->value());
    root.insert("circumferences", circumferences);

    const bool includePaths = m_includePhotoPaths->isChecked();
    QJsonObject photos;
    photos.insert("frontBody", serializeLandmarks(m_frontBody, includePaths, "frontBody"));
    photos.insert("sideBody", serializeLandmarks(m_sideBody, includePaths, "sideBody"));
    photos.insert("frontFace", serializeLandmarks(m_frontFace, includePaths, "frontFace"));
    photos.insert("sideFace", serializeLandmarks(m_sideFace, includePaths, "sideFace"));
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
