#include "HeadBodySeamAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace makeskin::uv {
namespace {
struct Vec3 { double v[3]{}; };
struct Key {
    long long a=0,b=0,c=0;
    bool operator<(const Key& other) const noexcept {
        if(a!=other.a)return a<other.a;
        if(b!=other.b)return b<other.b;
        return c<other.c;
    }
};
bool parseIndex(const std::string& token, long long& value) {
    const auto slash=token.find('/');
    const auto part=token.substr(0,slash);
    if(part.empty())return false;
    try { std::size_t used=0; value=std::stoll(part,&used); return used==part.size()&&value!=0; }
    catch(...) { return false; }
}
bool resolve(long long raw,std::size_t count,std::size_t& index) {
    const long long v=raw>0?raw-1:static_cast<long long>(count)+raw;
    if(v<0||v>=static_cast<long long>(count))return false;
    index=static_cast<std::size_t>(v); return true;
}
int axisIndex(SeamAxis axis) {
    switch(axis){case SeamAxis::X:return 0;case SeamAxis::Y:return 1;case SeamAxis::Z:return 2;}
    return 1;
}
}
bool HeadBodySeamAnalyzer::analyze(const std::string& objText,
                                   const std::string& requiredGroup,
                                   SeamAxis axis,
                                   double coordinate,
                                   double tolerance,
                                   SeamDiagnostic& output,
                                   std::string* error) {
    const auto fail=[error](const std::string& message){if(error)*error=message;return false;};
    if(!std::isfinite(coordinate)||!std::isfinite(tolerance)||tolerance<=0.0)
        return fail("Seam coordinate must be finite and tolerance must be positive.");
    std::istringstream input(objText);
    std::vector<Vec3> positions;
    std::string group,line;
    std::size_t lineNo=0;
    SeamDiagnostic report; report.coordinate=coordinate;
    std::map<Key,std::size_t> nodeIds;
    std::vector<std::set<std::size_t>> adjacency;
    std::vector<Vec3> nodePositions;
    const int axisId=axisIndex(axis);
    const int firstId=(axisId+1)%3;
    const int secondId=(axisId+2)%3;
    auto nodeFor=[&](const Vec3& p)->std::size_t {
        Key key{std::llround(p.v[0]/tolerance),std::llround(p.v[1]/tolerance),std::llround(p.v[2]/tolerance)};
        auto it=nodeIds.find(key);
        if(it!=nodeIds.end())return it->second;
        const std::size_t id=adjacency.size();
        nodeIds.emplace(key,id); adjacency.emplace_back(); nodePositions.push_back(p);
        return id;
    };
    while(std::getline(input,line)) {
        ++lineNo;
        std::istringstream row(line); std::string command;
        if(!(row>>command)||command[0]=='#')continue;
        if(command=="v") {
            Vec3 p;
            if(!(row>>p.v[0]>>p.v[1]>>p.v[2])||
               !std::isfinite(p.v[0])||!std::isfinite(p.v[1])||!std::isfinite(p.v[2]))
                return fail("Invalid OBJ vertex at line "+std::to_string(lineNo));
            positions.push_back(p);
        } else if(command=="g"||command=="o") {
            std::getline(row,group);
            const auto first=group.find_first_not_of(" \t");
            group=first==std::string::npos?std::string():group.substr(first);
        } else if(command=="f") {
            if(!requiredGroup.empty()&&group!=requiredGroup)continue;
            ++report.sourceFaceCount;
            std::vector<Vec3> polygon; std::string token;
            while(row>>token) {
                if(token[0]=='#')break;
                long long raw=0; std::size_t idx=0;
                if(!parseIndex(token,raw)||!resolve(raw,positions.size(),idx))
                    return fail("Invalid OBJ face position index at line "+std::to_string(lineNo));
                polygon.push_back(positions[idx]);
            }
            if(polygon.size()<3)return fail("OBJ face has fewer than three vertices at line "+std::to_string(lineNo));
            std::vector<Vec3> hits;
            bool coplanarEdge=false;
            for(std::size_t i=0;i<polygon.size();++i) {
                const Vec3& a=polygon[i]; const Vec3& b=polygon[(i+1)%polygon.size()];
                const double da=a.v[axisId]-coordinate, db=b.v[axisId]-coordinate;
                if(std::abs(da)<=tolerance&&std::abs(db)<=tolerance){coplanarEdge=true;continue;}
                Vec3 p{};
                if(std::abs(da)<=tolerance) { p=a; hits.push_back(p); }
                else if(std::abs(db)<=tolerance) { p=b; hits.push_back(p); }
                else if((da<0.0&&db>0.0)||(da>0.0&&db<0.0)) {
                    const double t=da/(da-db);
                    for(int k=0;k<3;++k)p.v[k]=a.v[k]+t*(b.v[k]-a.v[k]);
                    hits.push_back(p);
                }
            }
            std::vector<Vec3> unique;
            for(const auto& p:hits) {
                bool seen=false;
                for(const auto& q:unique) {
                    const double dx=p.v[0]-q.v[0],dy=p.v[1]-q.v[1],dz=p.v[2]-q.v[2];
                    if(dx*dx+dy*dy+dz*dz<=tolerance*tolerance){seen=true;break;}
                }
                if(!seen)unique.push_back(p);
            }
            if(coplanarEdge||unique.size()>2) { ++report.ambiguousFaceCount; continue; }
            if(unique.size()!=2)continue;
            ++report.intersectedFaceCount;
            const auto a=nodeFor(unique[0]),b=nodeFor(unique[1]);
            if(a==b){++report.ambiguousFaceCount;continue;}
            adjacency[a].insert(b); adjacency[b].insert(a);
        }
    }
    if(report.sourceFaceCount==0)return fail("No faces found for the requested OBJ group.");
    report.segmentCount=0;
    for(const auto& neighbours:adjacency)report.segmentCount+=neighbours.size();
    report.segmentCount/=2;
    report.seamVertexCount=adjacency.size();
    for(const auto& neighbours:adjacency) {
        if(neighbours.size()==1)++report.degreeOneVertexCount;
        else if(neighbours.size()!=2)++report.nonManifoldVertexCount;
    }
    std::vector<bool> visited(adjacency.size(),false);
    for(std::size_t i=0;i<adjacency.size();++i) {
        if(visited[i]||adjacency[i].empty())continue;
        ++report.connectedComponentCount;
        std::vector<std::size_t> stack{i}; visited[i]=true;
        while(!stack.empty()) {
            const auto current=stack.back();stack.pop_back();
            for(const auto next:adjacency[current])if(!visited[next]){visited[next]=true;stack.push_back(next);}
        }
    }
    if(!nodePositions.empty()) {
        report.hasBounds=true;
        report.minFirst=report.maxFirst=nodePositions.front().v[firstId];
        report.minSecond=report.maxSecond=nodePositions.front().v[secondId];
        for(const auto& p:nodePositions) {
            report.minFirst=std::min(report.minFirst,p.v[firstId]);
            report.maxFirst=std::max(report.maxFirst,p.v[firstId]);
            report.minSecond=std::min(report.minSecond,p.v[secondId]);
            report.maxSecond=std::max(report.maxSecond,p.v[secondId]);
        }
    }
    report.isSingleClosedLoop=report.segmentCount>0&&report.connectedComponentCount==1&&
        report.degreeOneVertexCount==0&&report.nonManifoldVertexCount==0&&report.ambiguousFaceCount==0&&
        report.seamVertexCount==report.segmentCount;
    if (report.isSingleClosedLoop && !adjacency.empty()) {
        std::vector<bool> contourVisited(adjacency.size(), false);
        std::size_t previous = adjacency.size();
        std::size_t current = 0;
        for (std::size_t step = 0; step <= adjacency.size(); ++step) {
            if (contourVisited[current]) {
                if (current != 0) report.isSingleClosedLoop = false;
                break;
            }
            contourVisited[current] = true;
            const auto& p = nodePositions[current];
            report.seamLoop.push_back({p.v[0], p.v[1], p.v[2]});
            std::size_t next = adjacency.size();
            for (const auto neighbour : adjacency[current]) {
                if (neighbour != previous) { next = neighbour; break; }
            }
            if (next == adjacency.size()) {
                report.isSingleClosedLoop = false;
                break;
            }
            if (next == 0) break;
            previous = current;
            current = next;
        }
        if (report.seamLoop.size() != adjacency.size()) report.isSingleClosedLoop = false;
        if (!report.isSingleClosedLoop) report.seamLoop.clear();
    }
    output=report;
    if(error)error->clear();
    return true;
}
} // namespace makeskin::uv
