#include "assets/AssetRecord.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <cassert>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    const QString idA = AssetRecord::stableId("MakeHuman", "skins\\female\\skin.png");
    const QString idB = AssetRecord::stableId("makehuman", "skins/female/skin.png");
    const QString idC = AssetRecord::stableId("mpfb2", "skins/female/skin.png");
    assert(idA == idB);
    assert(idA != idC);

    AssetRecord original;
    original.id = idA;
    original.providerId = "makehuman";
    original.assetType = "morph_target";
    original.nativeFormat = "target.gz";
    original.topologyHash = "hm08-topology-v1";
    original.meshProfileId = "hm08";
    original.uvProfileId = "hm08-uv";
    original.skeletonProfileId = "mh-skeleton";
    original.dependencies = {"base-mesh"};
    original.licenseId = "CC0-1.0";
    original.redistributionAllowed = true;
    original.licenseEvidencePath = "LICENSE.txt";
    original.compatibilityReasons = {"scanned"};
    original.formatParseStatus = "parsed";
    original.parserDiagnostics = {"texture missing"};

    const QJsonObject json = original.toJson();
    const AssetRecord restored = AssetRecord::fromJson(
        QJsonDocument(json).object());
    assert(restored.id == original.id);
    assert(restored.providerId == original.providerId);
    assert(restored.dependencies == original.dependencies);
    assert(restored.vertexCount == -1);
    assert(restored.formatParseStatus == "parsed");
    assert(restored.parserDiagnostics == original.parserDiagnostics);

    AssetCompatibilityProfile target;
    target.assetType = "morph_target";
    target.meshProfileId = "hm08";
    target.topologyHash = "hm08-topology-v1";
    target.uvProfileId = "hm08-uv";
    target.skeletonProfileId = "mh-skeleton";
    target.requiredDependencies = {"base-mesh"};

    const auto compatible = AssetCompatibility::evaluate(restored, target);
    assert(compatible.status == "compatible");
    assert(compatible.canApply());

    target.topologyHash = "different-topology";
    const auto incompatible = AssetCompatibility::evaluate(restored, target);
    assert(incompatible.status == "incompatible");
    assert(!incompatible.canApply());

    QString reason;
    assert(AssetCompatibility::mayRedistribute(restored, &reason));
    AssetRecord unknownLicense = restored;
    unknownLicense.licenseId.clear();
    assert(!AssetCompatibility::mayRedistribute(unknownLicense, &reason));
    assert(!reason.isEmpty());

    AssetRecord missingAttribution = restored;
    missingAttribution.attributionRequired = true;
    missingAttribution.author.clear();
    assert(!AssetCompatibility::mayRedistribute(missingAttribution, &reason));

    return 0;
}
