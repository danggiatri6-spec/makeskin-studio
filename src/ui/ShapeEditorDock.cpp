#include "ShapeEditorDock.h"
#include "Preview3D.h"
#include "material/MacroTargetStack.h"

#include <QDir>
#include <QDirIterator>
#include <QComboBox>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <algorithm>
#include <functional>

ShapeEditorDock::ShapeEditorDock(Preview3D *preview, const QString &assetRoot,
                                 QWidget *parent)
    : QDockWidget(tr("Shape Editor — MPFB2"), parent),
      m_preview(preview),
      m_targetRoot(QDir(assetRoot).filePath("mpfb2/targets"))
{
    setObjectName(QStringLiteral("ShapeEditorDock"));
    if (QDir(m_targetRoot).exists()) {
        QDirIterator scan(m_targetRoot, QStringList{"*.target", "*.target.gz"},
                          QDir::Files, QDirIterator::Subdirectories);
        while (scan.hasNext()) {
            const QString path = scan.next();
            const QString fileName = QFileInfo(path).fileName();
            const QString baseName = fileName.endsWith(".target.gz")
                ? fileName.left(fileName.size() - 10)
                : QFileInfo(fileName).completeBaseName();
            const QString relativeName = QDir(m_targetRoot).relativeFilePath(path).replace('\\', '/');
            const QString relativeStem = relativeName.endsWith(".target.gz")
                ? relativeName.left(relativeName.size() - 10)
                : relativeName.left(relativeName.size() - 7);
            if (!m_targetFiles.contains(relativeStem))
                m_targetFiles.insert(relativeStem, path);
            if (!m_targetFiles.contains(baseName))
                m_targetFiles.insert(baseName, path);
        }
    }
    setMinimumWidth(370);
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto *content = new QWidget(scroll);
    m_layout = new QVBoxLayout(content);
    m_layout->setContentsMargins(8, 8, 8, 8);
    m_layout->setSpacing(8);
    m_status = new QLabel(tr("Import MPFB2 Shape assets, then load a compatible hm08 base mesh."), content);
    m_status->setWordWrap(true);
    m_layout->addWidget(m_status);

    auto *styleGroup = new QGroupBox(tr("Avatar Visual Style"), content);
    auto *styleLayout = new QVBoxLayout(styleGroup);
    auto *styleRow = new QHBoxLayout();
    styleRow->addWidget(new QLabel(tr("Style profile"), styleGroup));
    m_styleSelector = new QComboBox(styleGroup);
    styleRow->addWidget(m_styleSelector, 1);
    styleLayout->addLayout(styleRow);
    m_styleStatus = new QLabel(styleGroup);
    m_styleStatus->setWordWrap(true);
    styleLayout->addWidget(m_styleStatus);
    m_layout->addWidget(styleGroup);
    loadStyleProfiles(assetRoot);
    connect(m_styleSelector, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        m_activeStyleId = m_styleSelector->itemData(index).toString();
        updateStyleStatus();
    });

    scroll->setWidget(content);
    setWidget(scroll);
    if (!buildFromMetadata())
        m_status->setText(tr("MPFB2 target.json is missing or invalid. Run tools/Import-MPFB2ShapeAssets.ps1."));
}

QString ShapeEditorDock::findTarget(const QString &name) const
{
    const QString normalized = name.trimmed().replace('\\', '/');
    return m_targetFiles.value(normalized);
}

bool ShapeEditorDock::buildFromMetadata()
{
    QFile file(QDir(m_targetRoot).filePath("target.json"));
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) return false;

    auto *cameraRow = new QWidget(this);
    auto *cameraLayout = new QHBoxLayout(cameraRow);
    cameraLayout->setContentsMargins(2, 2, 2, 2);
    const auto addCameraButton = [this, cameraRow, cameraLayout](const QString &label,
                                                                 const std::function<void()> &action) {
        auto *button = new QPushButton(label, cameraRow);
        button->setEnabled(false);
        cameraLayout->addWidget(button);
        m_cameraButtons.append(button);
        connect(button, &QPushButton::clicked, this, action);
    };
    addCameraButton(tr("Face"), [this] { if (m_preview) m_preview->frameFace(); });
    addCameraButton(tr("Front"), [this] { if (m_preview) m_preview->setFrontView(); });
    addCameraButton(tr("Side"), [this] { if (m_preview) m_preview->setSideView(); });
    addCameraButton(tr("Full Body"), [this] { if (m_preview) m_preview->frameFullBody(); });
    m_layout->addWidget(cameraRow);

    const QString macroPath = QDir(m_targetRoot).filePath("macrodetails/macro.json");
    QFile macroFile(macroPath);
    if (macroFile.open(QIODevice::ReadOnly)) {
        QJsonParseError macroError;
        const auto macroDoc = QJsonDocument::fromJson(macroFile.readAll(), &macroError);
        if (macroError.error == QJsonParseError::NoError && macroDoc.isObject()) {
            m_macroConfig = macroDoc.object();
            const auto macros = m_macroConfig.value("macrotargets").toObject();
            auto *macroGroup = new QGroupBox(tr("MPFB2 Phenotype"), this);
            auto *macroLayout = new QVBoxLayout(macroGroup);
            const auto addMacroControl = [this, macroGroup, macroLayout](
                                             const QString &key, const QString &label, int initial) {
                auto *row = new QWidget(macroGroup);
                auto *rowLayout = new QHBoxLayout(row);
                rowLayout->setContentsMargins(2, 1, 2, 1);
                auto *name = new QLabel(label, row);
                name->setMinimumWidth(120);
                auto *slider = new QSlider(Qt::Horizontal, row);
                slider->setRange(0, 1000);
                slider->setValue(initial);
                slider->setEnabled(false);
                auto *value = new QLabel(QString::number(initial / 10.0, 'f', 1), row);
                value->setMinimumWidth(42);
                rowLayout->addWidget(name);
                rowLayout->addWidget(slider, 1);
                rowLayout->addWidget(value);
                macroLayout->addWidget(row);
                m_macroSliders.insert(key, slider);
                connect(slider, &QSlider::valueChanged, this, [this, key, value](int v) {
                    value->setText(QString::number(v / 10.0, 'f', 1));
                    const float normalized = float(v) / 1000.0f;
                    if (key == "gender") m_phenotype.gender = normalized;
                    else if (key == "age") m_phenotype.age = normalized;
                    else if (key == "muscle") m_phenotype.muscle = normalized;
                    else if (key == "weight") m_phenotype.weight = normalized;
                    else if (key == "proportions") m_phenotype.proportions = normalized;
                    else if (key == "height") m_phenotype.height = normalized;
                    else if (key == "cupsize") m_phenotype.cupsize = normalized;
                    else if (key == "firmness") m_phenotype.firmness = normalized;
                    else if (key == "asian") m_phenotype.asian = normalized;
                    else if (key == "caucasian") m_phenotype.caucasian = normalized;
                    else if (key == "african") m_phenotype.african = normalized;
                    if (m_meshLoaded) applyMacroPhenotype();
                });
            };
            auto *bodyLabel = new QLabel(tr("Body"), macroGroup);
            bodyLabel->setStyleSheet("font-weight: bold;");
            macroLayout->addWidget(bodyLabel);
            for (const QString &key : QStringList{"gender", "age", "muscle", "weight", "height", "proportions"})
                addMacroControl(key, macros.value(key).toObject().value("label").toString(key), 500);
            auto *breastLabel = new QLabel(tr("Breast shape"), macroGroup);
            breastLabel->setStyleSheet("font-weight: bold;");
            macroLayout->addWidget(breastLabel);
            for (const QString &key : QStringList{"cupsize", "firmness"})
                addMacroControl(key, macros.value(key).toObject().value("label").toString(key), 500);
            auto *raceLabel = new QLabel(tr("Race mixture"), macroGroup);
            raceLabel->setStyleSheet("font-weight: bold;");
            macroLayout->addWidget(raceLabel);
            addMacroControl("asian", tr("Asian"), 330);
            addMacroControl("caucasian", tr("Caucasian"), 330);
            addMacroControl("african", tr("African"), 330);
            m_layout->addWidget(macroGroup);
        }
    }

    const auto root = doc.object();
    QStringList sections = root.keys();
    const auto faceSectionRank = [](const QString &section) {
        static const QStringList faceSections{
            "head", "eyes", "eyebrows", "forehead", "nose",
            "mouth", "chin", "cheek", "ears"
        };
        const int index = faceSections.indexOf(section, 0, Qt::CaseInsensitive);
        return index < 0 ? 100 : index;
    };
    std::sort(sections.begin(), sections.end(), [&](const QString &a, const QString &b) {
        const int rankA = faceSectionRank(a);
        const int rankB = faceSectionRank(b);
        if (rankA != rankB) return rankA < rankB;
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });
    int total = 0;
    for (const QString &sectionName : sections) {
        const auto section = root.value(sectionName).toObject();
        auto *group = new QGroupBox(section.value("label").toString(sectionName), this);
        auto *groupLayout = new QVBoxLayout(group);
        const auto categories = section.value("categories").toArray();
        for (const auto &categoryValue : categories) {
            const auto category = categoryValue.toObject();
            const auto opposites = category.value("opposites").toObject();
            const QString label = category.value("label").toString(category.value("name").toString());
            const bool sided = category.value("has_left_and_right").toBool(false);
            const QStringList sides = sided ? QStringList{"left", "right"} : QStringList{"unsided"};
            for (const QString &side : sides) {
                const QString lowKey = side == "left" ? "negative-left" :
                                       side == "right" ? "negative-right" : "negative-unsided";
                const QString highKey = side == "left" ? "positive-left" :
                                        side == "right" ? "positive-right" : "positive-unsided";
                const QString lowName = opposites.value(lowKey).toString();
                const QString highName = opposites.value(highKey).toString();
                QString lowPath = findTarget(lowName);
                QString highPath = findTarget(highName);
                bool oneSided = false;
                if (lowPath.isEmpty() || highPath.isEmpty()) {
                    if (sided) continue;
                    const auto targetNames = category.value("targets").toArray();
                    // Only expose a standalone one-sided slider when metadata
                    // explicitly defines exactly one target for this category.
                    // Picking the first of several variants would silently
                    // bind an unrelated morph to the UI control.
                    if (targetNames.size() != 1) continue;
                    const QString onlyName = targetNames.first().toString();
                    highPath = findTarget(onlyName);
                    if (highPath.isEmpty()) continue;
                    lowPath.clear();
                    oneSided = true;
                }

                Control control;
                control.id = sectionName + "/" + category.value("name").toString() + "/" + side;
                control.label = sided ? QString("%1 (%2)").arg(label, side) : label;
                control.lowPath = lowPath;
                control.highPath = highPath;
                control.oneSided = oneSided;

                auto *row = new QWidget(group);
                auto *rowLayout = new QHBoxLayout(row);
                rowLayout->setContentsMargins(2, 1, 2, 1);
                const QString categoryName = category.value("name").toString();
                const QString illustrationPath = QDir(m_targetRoot).filePath(
                    QString("_images/%1.png").arg(categoryName));
                if (QFileInfo::exists(illustrationPath)) {
                    auto *illustration = new QLabel(row);
                    illustration->setFixedSize(52, 52);
                    illustration->setAlignment(Qt::AlignCenter);
                    illustration->setPixmap(QPixmap(illustrationPath).scaled(
                        48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                    illustration->setToolTip(control.label);
                    rowLayout->addWidget(illustration);
                } else {
                    auto *placeholder = new QLabel(categoryName.left(2).toUpper(), row);
                    placeholder->setFixedSize(52, 52);
                    placeholder->setAlignment(Qt::AlignCenter);
                    placeholder->setStyleSheet("QLabel { background: #303943; color: #d7e0e8; border: 1px solid #596775; border-radius: 4px; font-weight: bold; }");
                    placeholder->setToolTip(tr("No MPFB2 illustration is available for %1").arg(control.label));
                    rowLayout->addWidget(placeholder);
                }
                auto *nameLabel = new QLabel(control.label, row);
                nameLabel->setMinimumWidth(120);
                nameLabel->setToolTip(control.id);
                control.slider = new QSlider(Qt::Horizontal, row);
                control.slider->setRange(control.oneSided ? 0 : -100, 100);
                control.slider->setValue(0);
                control.slider->setEnabled(false);
                auto *valueLabel = new QLabel("0", row);
                valueLabel->setMinimumWidth(32);
                valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
                rowLayout->addWidget(nameLabel);
                rowLayout->addWidget(control.slider, 1);
                rowLayout->addWidget(valueLabel);
                groupLayout->addWidget(row);

                const QString channelId = control.id;
                connect(control.slider, &QSlider::valueChanged, this,
                        [this, channelId, valueLabel, slider = control.slider](int value) {
                    valueLabel->setText(QString::number(value));
                    if (!m_preview || !m_meshLoaded) return;
                    auto it = std::find_if(m_controls.begin(), m_controls.end(),
                        [&channelId](const Control &item) { return item.id == channelId; });
                    if (it == m_controls.end()) return;
                    if (!it->loaded) {
                        QString error;
                        it->loaded = it->oneSided
                            ? m_preview->loadMorphTargetOneSided(it->id, it->highPath, it->label, &error)
                            : m_preview->loadMorphTargetPair(it->id, it->lowPath, it->highPath, it->label, &error);
                        if (!it->loaded) {
                            slider->setEnabled(false);
                            slider->setToolTip(error);
                            m_status->setText(tr("Cannot load Shape target %1: %2").arg(it->label, error));
                            return;
                        }
                    }
                    const float weight = it->oneSided ? float(value) / 100.0f
                                                      : 0.5f + float(value) / 200.0f;
                    m_preview->setMorphChannelWeight(channelId, weight);
                });
                m_controls.append(control);
                ++total;
            }
        }
        if (groupLayout->count() > 0) m_layout->addWidget(group);
        else delete group;
    }
    m_layout->addStretch(1);
    m_status->setText(tr("%1 Shape controls discovered from MPFB2 target.json. Load a matching base mesh to activate them.")
                          .arg(total));
    return total > 0;
}

void ShapeEditorDock::loadStyleProfiles(const QString &assetRoot)
{
    const QString profileRoot = QDir(assetRoot).filePath("../avatar-styles");
    const QStringList profileFiles{
        QDir(profileRoot).filePath("semi-realistic.json"),
        QDir(profileRoot).filePath("anime.json")
    };
    for (const QString &path : profileFiles) {
        makeskin::AvatarStyleProfile profile;
        QString error;
        if (!makeskin::AvatarStyleProfile::loadFromFile(path, &profile, &error)) {
            m_styleStatus->setText(tr("Cannot load style profile %1: %2").arg(path, error));
            continue;
        }
        m_styleProfiles.insert(profile.id, profile);
        m_styleSelector->addItem(profile.displayName, profile.id);
    }
    if (m_styleSelector->count() > 0) {
        m_activeStyleId = m_styleSelector->currentData().toString();
        updateStyleStatus();
    } else {
        m_styleSelector->setEnabled(false);
        m_styleStatus->setText(tr("No avatar style profiles were found in assets/avatar-styles."));
    }
}

void ShapeEditorDock::updateStyleStatus()
{
    if (!m_styleStatus) return;
    const auto it = m_styleProfiles.constFind(m_activeStyleId);
    if (it == m_styleProfiles.cend()) return;

    const makeskin::AvatarStyleProfile &profile = it.value();
    const bool hm08Style = profile.family == QStringLiteral("semi_realistic") &&
                           profile.isCompatible(QStringLiteral("mpfb2-hm08-v1"));
    const bool hm08EditingEnabled = m_meshLoaded && hm08Style;

    // MPFB2 morphs and macro phenotype controls must never be applied to
    // another topology (in particular, the future MakeSkin Anime mesh).
    for (Control &control : m_controls) {
        if (control.slider)
            control.slider->setEnabled(hm08EditingEnabled);
    }
    for (auto macro = m_macroSliders.begin(); macro != m_macroSliders.end(); ++macro) {
        if (macro.value())
            macro.value()->setEnabled(hm08EditingEnabled);
    }

    if (profile.family == QStringLiteral("anime")) {
        m_styleStatus->setText(
            tr("Anime profile selected. It requires the MakeSkin Anime Human base mesh; "
               "all MPFB2 hm08 morph controls are disabled for topology safety. The anime "
               "geometry and eye assets are not yet implemented."));
        return;
    }
    if (hm08EditingEnabled) {
        int availableFaceBindings = 0;
        int totalFaceBindings = 0;
        for (auto binding = profile.semanticTargetBindings.cbegin();
             binding != profile.semanticTargetBindings.cend(); ++binding) {
            totalFaceBindings += binding.value().size();
            for (const QString &controlId : binding.value()) {
                const bool found = std::any_of(m_controls.cbegin(), m_controls.cend(),
                    [&controlId](const Control &control) { return control.id == controlId; });
                if (found) ++availableFaceBindings;
            }
        }
        m_styleStatus->setText(
            tr("Semi-realistic profile: %1 of %2 mapped face morph controls are present in the loaded hm08 library. "
               "Face sections are listed first in Shape Editor. Independent eye geometry and dedicated style materials remain pending.")
                .arg(availableFaceBindings).arg(totalFaceBindings));
    } else {
        m_styleStatus->setText(
            tr("Semi-realistic profile supports the validated MPFB2 hm08 base mesh. "
               "Load the matching hm08 mesh to enable anatomical controls."));
    }
}

void ShapeEditorDock::applyMacroPhenotype()
{
    if (!m_preview || !m_meshLoaded || m_macroConfig.isEmpty()) return;
    const auto stack = makeskin::MacroTargetStack::calculate(m_macroConfig, m_phenotype);
    QVector<QPair<QString, float>> resolved;
    int missing = 0;
    for (const auto &entry : stack) {
        const QString path = findTarget(entry.name);
        if (path.isEmpty()) {
            ++missing;
            continue;
        }
        resolved.append(qMakePair(path, entry.weight));
    }
    if (missing > 0) {
        m_status->setText(tr("MPFB2 phenotype not applied: %1 of %2 required target files are missing.")
                              .arg(missing).arg(stack.size()));
        return;
    }
    QString error;
    if (!m_preview->setMacroTargetStack(resolved, &error)) {
        m_status->setText(tr("Macro phenotype could not be applied: %1").arg(error));
        return;
    }
    m_status->setText(tr("MPFB2 phenotype: %1 weighted targets applied; %2 target files missing.")
                          .arg(resolved.size()).arg(missing));
}

void ShapeEditorDock::setControlsEnabled(bool enabled)
{
    for (Control &control : m_controls)
        if (control.slider) control.slider->setEnabled(enabled && control.loaded);
}

void ShapeEditorDock::setMeshLoaded(bool loaded)
{
    m_meshLoaded = loaded && m_preview && m_preview->hasMesh() &&
                   m_preview->meshBaseMeshName().compare("hm08", Qt::CaseInsensitive) == 0;
    QString topologyError;
    if (m_meshLoaded) {
        const QString referenceMesh = QDir::cleanPath(
            QDir(m_targetRoot).filePath("../3dobjs/base.obj"));
        m_meshLoaded = m_preview->validateAgainstBaseMesh(referenceMesh, &topologyError);
    }
    for (auto it = m_macroSliders.begin(); it != m_macroSliders.end(); ++it)
        if (it.value()) it.value()->setEnabled(m_meshLoaded);
    for (QPushButton *button : m_cameraButtons)
        if (button) button->setEnabled(m_meshLoaded);
    for (Control &control : m_controls) {
        control.loaded = false;
        if (control.slider) control.slider->setEnabled(m_meshLoaded);
    }
    updateStyleStatus();
    if (!m_meshLoaded) {
        m_status->setText(topologyError.isEmpty()
            ? tr("MPFB2 bundled targets require the exact MakeHuman hm08 base mesh.")
            : tr("MPFB2 Shape editing is disabled: %1").arg(topologyError));
        return;
    }

    applyMacroPhenotype();
    const QString macroStatus = m_status->text();
    const QString localStatus = tr("%1 local Shape controls available; target files load on first adjustment.")
                                    .arg(m_controls.size());
    m_status->setText(m_macroConfig.isEmpty() ? localStatus : macroStatus + "\n" + localStatus);
}
