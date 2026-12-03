#include "uv/UVFeatureMappingProfile.h"
#include "headtexture/FacePatchComposer.h"
#include <QCoreApplication>
#include <QColor>
#include <QJsonObject>
#include <QImage>
#include <cassert>
#include <cmath>
using namespace makeskin::uv;
int main(int argc,char **argv) {
 QCoreApplication app(argc,argv); UVFeatureMappingProfile p;
 p.setTargetBinding("hm08", "hm08-head-uv", "head");
 UVFeatureMapping eye; eye.featureId="left-eye"; eye.photoSourceRect=QRectF(.25,.3,.18,.1);
 eye.uvAnchorRect=QRectF(.2,.4,.12,.06); eye.scaleX=.85; eye.scaleY=1.1;
 eye.offsetX=.01; eye.offsetY=-.005; eye.featherFraction=.12; assert(p.add(eye));
 UVFeatureMapping nose=eye; nose.featureId="nose"; nose.uvAnchorRect=QRectF(.45,.5,.08,.12);
 nose.scaleX=1.2; nose.scaleY=.9; nose.symmetry=FeatureSymmetryMode::Independent; assert(p.add(nose));
 const QRectF er=p.destinationRect("left-eye"), nr=p.destinationRect("nose");
 assert(!er.isEmpty()&&!nr.isEmpty()); assert(std::abs(er.width()-.102)<1e-9);
 assert(std::abs(er.height()-.066)<1e-9); assert(std::abs(nr.width()-.096)<1e-9);
 assert(std::abs(nr.height()-.108)<1e-9); assert(p.destinationRect("missing").isEmpty());
 UVFeatureMapping invalid=eye; invalid.scaleY=0; assert(!p.update(invalid));
 UVFeatureMappingProfile restored; assert(UVFeatureMappingProfile::fromJson(p.toJson(),&restored));
 assert(restored.size()==2); assert(restored.modelId()=="hm08");
 assert(restored.uvSetId()=="hm08-head-uv"); assert(restored.textureTargetId()=="head"); assert(std::abs(restored.mapping("left-eye").scaleX-.85)<1e-9);
 QJsonObject bad=p.toJson(); bad.insert("schemaVersion",99); assert(!UVFeatureMappingProfile::fromJson(bad,&restored));
 UVFeatureMapping outside=eye; outside.featureId="outside"; outside.offsetX=.9;
 assert(p.add(outside)); assert(p.destinationRect("outside").isEmpty());
 QImage base(1000,1000,QImage::Format_ARGB32); base.fill(Qt::blue);
 QImage photo(1000,1000,QImage::Format_ARGB32); photo.fill(Qt::red);
 makeskin::headtexture::ComposeSettings composeSettings; composeSettings.featherFraction=0.0;
 composeSettings.preserveAspectRatio=false;
 const auto eyePatch=makeskin::headtexture::FacePatchComposer::compose(
     base,photo,p.mapping("left-eye").photoSourceRect,er,composeSettings);
 assert(eyePatch.ok); assert(eyePatch.destinationPixels.width()==102);
 assert(eyePatch.destinationPixels.height()==66);
 assert(eyePatch.image.pixelColor(eyePatch.destinationPixels.center())==QColor(Qt::red));
 return 0;
}
