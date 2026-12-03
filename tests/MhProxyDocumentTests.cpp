#include "material/MhProxyDocument.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
int main(){
 const auto root=std::filesystem::temp_directory_path()/"makeskin_proxy_document_test";
 std::filesystem::remove_all(root); std::filesystem::create_directories(root/"materials");
 std::ofstream(root/"body.obj")<<"# test mesh\\n";
 std::ofstream(root/"materials"/"body.mhmat")<<"name test\\n";
 const auto proxyPath=root/"female.mhclo";
 {std::ofstream p(proxyPath); p<<"# asset metadata\\n# author: Jane Doe\\n# license: CC-BY 4.0\\n# description A fitted test garment\\n"
 <<"name Female Test Garment\\nuuid abc-123\\nbasemesh hm08\\nobj_file body.obj\\nmaterial materials/body.mhmat\\ntag casual\\ntag female\\nx_scale 10 20 1.2\\ny_scale 30 40 1.1\\nz_scale 50 60 0.9\\nz_depth 42\\nverts 0\\n"
 <<"12\\n20 21 22 0.2 0.3 0.5 0.01 -0.02 0.03\\nmaterial materials/body.mhmat\\nvertexboneweights_file body.mhw\\n\\ndelete_verts\\n100 - 102 200 205 - 206\\n";}
 makeskin::MhProxyDocument d; std::string error; assert(d.loadFromFile(proxyPath.string(),&error));
 assert(d.name()=="Female Test Garment"&&d.uuid()=="abc-123");
 assert(d.author()=="Jane Doe"&&d.license()=="CC-BY 4.0");
 assert(d.description()=="A fitted test garment"&&d.baseMesh()=="hm08");
 assert(d.vertexBoneWeightsFile()=="body.mhw"&&d.tags().size()==2);
 assert(d.vertexMappings().size()==2&&d.vertexMappings()[0].exactMatch);
 assert(d.vertexMappings()[0].exactVertex==12&&!d.vertexMappings()[1].exactMatch);
 assert(d.vertexMappings()[1].baseVertices[2]==22);
 assert(d.vertexMappings()[1].weights[2]==0.5f);
 assert(d.vertexMappings()[1].offset[1]==-0.02f);
 assert(d.deletedVertices().size()==6&&d.deletedVertices().front()==100&&d.deletedVertices().back()==206);
 assert(d.xScale().minimumVertex==10&&d.zScale().factor==0.9f&&d.zDepth()==42);
 assert(std::filesystem::exists(makeskin::MhProxyDocument::resolveReferencePath(proxyPath.string(),d.objFile())));
 assert(std::filesystem::exists(makeskin::MhProxyDocument::resolveReferencePath(proxyPath.string(),d.materialFile())));
 {std::ofstream p(root/"bad.mhclo");p<<"obj_file body.obj\\nverts 0\\n1 2\\n";}
 assert(!d.loadFromFile((root/"bad.mhclo").string(),&error)&&!error.empty());
 std::filesystem::remove_all(root); std::cout<<"MHCLO tests passed\\n"; return 0;
}