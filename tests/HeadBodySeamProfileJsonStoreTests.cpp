#include "app/HeadBodySeamProfileJsonStore.h"

#include <QTemporaryDir>

#include <cassert>
#include <iostream>

using makeskin::uv::HeadBodySeamProfile;
using makeskin::uv::SeamReviewStatus;
using makeskin::app::HeadBodySeamProfileJsonStore;

static HeadBodySeamProfile makeCandidate() {
    HeadBodySeamProfile profile;
    profile.sourceMeshSha256 = std::string(64, 'a');
    profile.sourceVertexCount = 19158;
    profile.sourceFaceCount = 13378;
    profile.sourceGroup = "body";
    profile.axis = makeskin::uv::SeamAxis::Y;
    profile.coordinate = 6.0;
    profile.tolerance = 1e-6;
    profile.seamLoop = {
        {-1.0, 6.0, -1.0}, {1.0, 6.0, -1.0},
        {1.0, 6.0, 1.0}, {-1.0, 6.0, 1.0}
    };
    return profile;
}

int main() {
    QString error;
    auto candidate = makeCandidate();
    const QByteArray json = HeadBodySeamProfileJsonStore::serialize(candidate, &error);
    assert(!json.isEmpty());
    assert(error.isEmpty());

    HeadBodySeamProfile decoded;
    assert(HeadBodySeamProfileJsonStore::deserialize(json, decoded, &error));
    assert(decoded.schemaVersion == 2);
    assert(decoded.sourceMeshSha256 == candidate.sourceMeshSha256);
    assert(decoded.sourceVertexCount == candidate.sourceVertexCount);
    assert(decoded.sourceFaceCount == candidate.sourceFaceCount);
    assert(decoded.sourceGroup == "body");
    assert(decoded.reviewStatus == SeamReviewStatus::Candidate);
    assert(decoded.seamLoop.size() == candidate.seamLoop.size());
    assert(decoded.reviewedBy.empty() && decoded.reviewRecord.empty());

    // Approval is preserved only when it was explicitly present in the file
    // and passes the review-audit validation gate.
    auto approved = candidate;
    approved.reviewStatus = SeamReviewStatus::Approved;
    approved.reviewedBy = "human reviewer";
    approved.reviewRecord = "review record id / rationale";
    const QByteArray approvedJson = HeadBodySeamProfileJsonStore::serialize(approved, &error);
    assert(!approvedJson.isEmpty());
    HeadBodySeamProfile approvedDecoded;
    assert(HeadBodySeamProfileJsonStore::deserialize(approvedJson, approvedDecoded, &error));
    assert(approvedDecoded.reviewStatus == SeamReviewStatus::Approved);
    assert(approvedDecoded.reviewedBy == approved.reviewedBy);

    // Missing audit metadata must never load as Approved.
    QByteArray missingAudit = approvedJson;
    missingAudit.replace("\"reviewedBy\": \"human reviewer\"", "\"reviewedBy\": \"\"");
    HeadBodySeamProfile rejected;
    assert(!HeadBodySeamProfileJsonStore::deserialize(missingAudit, rejected, &error));

    // Unknown schema versions and malformed JSON fail closed.
    assert(!HeadBodySeamProfileJsonStore::deserialize(
        QByteArray("{\"schemaVersion\":99}"), rejected, &error));
    assert(!HeadBodySeamProfileJsonStore::deserialize(QByteArray("{"), rejected, &error));

    // File save uses QSaveFile's atomic commit path.
    QTemporaryDir temp;
    assert(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("hm08-head-body-seam.json"));
    assert(HeadBodySeamProfileJsonStore::saveFile(path, candidate, &error));
    HeadBodySeamProfile fileDecoded;
    assert(HeadBodySeamProfileJsonStore::loadFile(path, fileDecoded, &error));
    assert(fileDecoded.sourceMeshSha256 == candidate.sourceMeshSha256);
    assert(fileDecoded.reviewStatus == SeamReviewStatus::Candidate);

    // Serialization rejects structurally invalid profiles.
    auto invalid = candidate;
    invalid.sourceGroup.clear();
    assert(HeadBodySeamProfileJsonStore::serialize(invalid, &error).isEmpty());
    assert(!error.isEmpty());

    std::cout << "HeadBodySeamProfileJsonStoreTests passed\n";
}
