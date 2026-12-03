#include "material/MhMatDocument.h"
#include <cstdlib>
#include <iostream>
#include <array>
#include <cmath>
namespace { void require(bool c,const char*m){if(!c){std::cerr<<"FAIL: "<<m<<'\n';std::exit(1);}} }
int main(){
 makeskin::MhMatDocument d; std::string error;
 const std::string source="# material test\n\nname Test Skin\ndiffuseColor 0.8 0.6 0.5\nspecularColor 0.1 0.2 0.3\nroughness 0.65\ntransparent false\ndiffuseTexture textures/skin.png\nnormalmapTexture maps/normal.png\nshaderParam litsphereTexture shaders/lit.png\ntag skin\ntag female\nfutureVendorField keep this entire value\n// trailing comment";
 require(d.parse(source,&error),"valid MHMAT parses");
 require(d.name()=="Test Skin","name metadata");
 require(d.value("NAME")=="Test Skin","case insensitive keys");
 require(d.value("futureVendorField")=="keep this entire value","unknown key preserved");
 require(d.serialize()==source,"comments and order round trip");
 std::array<float,3> color{}; require(d.color3("diffuseColor",&color),"typed RGB parses");
 require(std::abs(color[2]-0.5f)<0.0001f,"RGB channel");
 float rough=0; require(d.scalar("roughness",&rough)&&std::abs(rough-.65f)<.0001f,"typed scalar");
 bool transparent=true; require(d.boolean("transparent",&transparent)&&!transparent,"typed boolean");
 require(d.tags().size()==2,"repeatable tags");
 const auto maps=d.textureReferences("materials/skin.mhmat");
 require(maps.size()==3,"texture channels enumerated including shader texture");
 require(maps[0].resolvedPath=="materials/textures/skin.png","relative texture resolved");
 require(maps[1].key=="normalmapTexture","normal map key retained");\n require(maps[2].key=="shaderParam litsphereTexture"&&maps[2].authoredPath=="shaders/lit.png","shader texture reference parsed");
 d.setValue("roughness","0.4"); require(d.value("roughness")=="0.4","set updates last occurrence");
 d.remove("normalmapTexture"); require(d.values("normalmapTexture").empty(),"remove works");
 require(!d.parse("missingValue\n",&error)&&!error.empty(),"malformed line rejected");
 std::cout<<"MHMAT tests passed\n"; return 0;
}