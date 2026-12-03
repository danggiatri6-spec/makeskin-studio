#include "MhProxyDocument.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>

namespace makeskin {
namespace {
std::string trim(const std::string& value)
{
    const auto first = std::find_if_not(value.begin(), value.end(),
        [](unsigned char c) { return std::isspace(c) != 0; });
    if (first == value.end()) return {};
    const auto last = std::find_if_not(value.rbegin(), value.rend(),
        [](unsigned char c) { return std::isspace(c) != 0; }).base();
    return std::string(first, last);
}
std::vector<std::string> split(const std::string& line)
{
    std::istringstream in(line);
    std::vector<std::string> result;
    std::string token;
    while (in >> token) result.push_back(token);
    return result;
}
bool integer(const std::string& s, int* out)
{
    try { std::size_t n=0; int v=std::stoi(s,&n); if(n!=s.size())return false; *out=v; return true; }
    catch (...) { return false; }
}
bool real(const std::string& s, float* out)
{
    try { std::size_t n=0; float v=std::stof(s,&n); if(n!=s.size()||!std::isfinite(v))return false; *out=v; return true; }
    catch (...) { return false; }
}
std::string lower(std::string s)
{
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
    return s;
}
}

bool MhProxyDocument::loadFromFile(const std::string& path, std::string* error)
{
    m_name.clear(); m_uuid.clear(); m_objFile.clear(); m_materialFile.clear();
    m_baseMesh.clear(); m_author.clear(); m_license.clear(); m_description.clear();
    m_vertexBoneWeightsFile.clear(); m_tags.clear(); m_vertexMappings.clear();
    m_deletedVertices.clear(); m_xScale={}; m_yScale={}; m_zScale={}; m_zDepth=50;

    std::ifstream input(path);
    if (!input) { if(error)*error="Cannot open proxy file: "+path; return false; }

    enum class Section { None, Verts, DeleteVerts };
    Section section=Section::None;
    std::string line;
    std::size_t lineNo=0;
    std::unordered_set<int> deleted;

    while (std::getline(input,line)) {
        ++lineNo;
        const std::string cleaned=trim(line);
        if (cleaned.empty()) { section=Section::None; continue; }

        if (cleaned[0]=='#') {
            const auto words=split(cleaned);
            if (words.size()>=3 && words[0]=="#") {
                const auto key=lower(words[1]);
                const auto firstSpace=cleaned.find(words[1]);
                const auto remainder=firstSpace==std::string::npos?std::string{}:
                    trim(cleaned.substr(firstSpace+words[1].size()));
                if (key.find("author")!=std::string::npos) m_author=remainder;
                else if (key.find("license")!=std::string::npos) m_license=remainder;
                else if (key.find("description")!=std::string::npos) m_description=remainder;
            }
            continue;
        }

        const auto words=split(cleaned);
        if (words.empty()) continue;
        const std::string key=lower(words[0]);

        // These declarations are legal inside the verts block.
        if (key=="material" && words.size()>=2) { m_materialFile=words[1]; continue; }
        if (key.rfind("vertexboneweights",0)==0 && words.size()>=2) {
            m_vertexBoneWeightsFile=words[1]; continue;
        }

        if (section==Section::Verts) {
            if (words.size()==1) {
                int index=-1;
                if (!integer(words[0],&index) || index < 0) { section=Section::None; continue; }
                MhProxyVertexMapping mapping; mapping.exactMatch=true; mapping.exactVertex=index;
                m_vertexMappings.push_back(mapping); continue;
            }
            if (words.size()>=9) {
                MhProxyVertexMapping mapping;
                bool valid=true;
                for(int i=0;i<3;++i) valid = integer(words[static_cast<std::size_t>(i)],&mapping.baseVertices[static_cast<std::size_t>(i)]) && mapping.baseVertices[static_cast<std::size_t>(i)] >= 0 && valid;
                for(int i=0;i<3;++i) valid = real(words[static_cast<std::size_t>(i+3)],&mapping.weights[static_cast<std::size_t>(i)]) && valid;
                for(int i=0;i<3;++i) valid = real(words[static_cast<std::size_t>(i+6)],&mapping.offset[static_cast<std::size_t>(i)]) && valid;
                const float sum=mapping.weights[0]+mapping.weights[1]+mapping.weights[2];
                if(!valid || std::abs(sum-1.f)>0.02f) {
                    if(error)*error="Invalid weighted vertex mapping at line "+std::to_string(lineNo)+".";
                    return false;
                }
                m_vertexMappings.push_back(mapping); continue;
            }
            if(error)*error="Invalid vertex mapping at line "+std::to_string(lineNo)+": expected 1 or at least 9 fields.";
            return false;
        }

        if (section==Section::DeleteVerts) {
            std::size_t i=0;
            while(i<words.size()) {
                int first=-1;
                if(!integer(words[i],&first) || first < 0) { section=Section::None; break; }
                ++i;
                int last=first;
                if(i<words.size() && words[i]=="-") {
                    if(i+1>=words.size() || !integer(words[i+1],&last) || last<first || last<0) {
                        if(error)*error="Invalid delete_verts range at line "+std::to_string(lineNo)+".";
                        return false;
                    }
                    i+=2;
                }
                if(last-first>1000000) { if(error)*error="delete_verts range is unreasonably large."; return false; }
                for(int v=first;v<=last;++v) deleted.insert(v);
            }
            continue;
        }

        if(key=="verts") {
            if(words.size()<2) { if(error)*error="verts section requires its start index at line "+std::to_string(lineNo)+"."; return false; }
            int start=0;
            if(!integer(words[1],&start) || start < 0) { if(error)*error="Invalid verts start index at line "+std::to_string(lineNo)+"."; return false; }
            section=Section::Verts; continue;
        }
        if(key=="delete_verts") { section=Section::DeleteVerts; continue; }

        if(words.size()<2) continue;
        const std::string value=trim(cleaned.substr(cleaned.find_first_of(" \t")+1));
        if(key=="obj_file") m_objFile=value;
        else if(key=="material") m_materialFile=value;
        else if(key=="basemesh") m_baseMesh=value;
        else if(key=="name") m_name=value;
        else if(key=="uuid") m_uuid=words[1];
        else if(key=="author") m_author=value;
        else if(key=="license") m_license=value;
        else if(key=="description") m_description=value;
        else if(key=="tag") m_tags.push_back(lower(words[1]));
        else if(key=="vertexboneweights_file" || key.rfind("vertexboneweights",0)==0) m_vertexBoneWeightsFile=words[1];
        else if(key=="z_depth") { int n=0; if(integer(words[1],&n))m_zDepth=n; }
        else if(key=="x_scale" || key=="y_scale" || key=="z_scale") {
            if(words.size()<4) { if(error)*error="Invalid scale reference at line "+std::to_string(lineNo)+"."; return false; }
            MhProxyScaleReference scale;
            if(!integer(words[1],&scale.minimumVertex)||scale.minimumVertex<0||!integer(words[2],&scale.maximumVertex)||scale.maximumVertex<0||
               !real(words[3],&scale.factor)||scale.maximumVertex<scale.minimumVertex) {
                if(error)*error="Invalid scale reference at line "+std::to_string(lineNo)+"."; return false;
            }
            if(key=="x_scale")m_xScale=scale; else if(key=="y_scale")m_yScale=scale; else m_zScale=scale;
        }
    }
    if(input.bad()) { if(error)*error="Read error in proxy file: "+path; return false; }
    if(m_objFile.empty()) { if(error)*error="Proxy file has no obj_file entry."; return false; }
    m_deletedVertices.assign(deleted.begin(),deleted.end());
    std::sort(m_deletedVertices.begin(),m_deletedVertices.end());
    if(error)error->clear();
    return true;
}

std::string MhProxyDocument::resolveReferencePath(const std::string& proxyFile,
                                                   const std::string& reference,
                                                   const std::string& defaultExtension)
{
    if(reference.empty())return {};
    std::filesystem::path candidate(reference);
    if(candidate.is_relative())candidate=std::filesystem::path(proxyFile).parent_path()/candidate;
    if(!std::filesystem::exists(candidate)&&candidate.extension().empty()&&!defaultExtension.empty()){
        auto withExtension=candidate; withExtension+=defaultExtension;
        if(std::filesystem::exists(withExtension))candidate=withExtension;
    }
    return candidate.lexically_normal().string();
}
} // namespace makeskin
