#include "scene.hpp"
#include <cstdio>
using namespace forge::scene;
int main(){
    Mesh m;
    int seen[forge::Pieces]={};
    for(auto& s:m.surfaces){
        if(s.piece<0||s.piece>=forge::Pieces)return 1;
        seen[s.piece]+=s.last-s.first;
    }
    for(auto n:seen)if(n<500)return 2;
    for(auto& f:m.faces){
        const auto a=m.vertices.at(f.a),b=m.vertices.at(f.b),c=m.vertices.at(f.c);
        if(!std::isfinite(a.v.length())||((b.v-a.v).cross(c.v-a.v)).length()<1.e-9f)return 3;
    }
    std::printf("%zu vertices, %zu triangles, %zu lathed surfaces, 12 parts\n",m.vertices.size(),m.faces.size(),m.surfaces.size());
}
