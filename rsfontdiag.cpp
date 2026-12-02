#include "rsglyph.h"
#include <iostream>
#include <iomanip>

int main(int argc,char** argv) {
    if(argc!=2){std::cerr<<"Usage: rsfontdiag dataset\n";return 1;}
    try {
        const std::string dir=argv[1];
        const auto labels=rs::read_labels(dir);
        const auto lines=rs::line_bounds(labels);
        rs::Image im;
        std::string current;
        size_t empty=0;
        std::cout<<"image\ttext_index\tcodepoint\twidth\theight\talpha_pixels\tbright_pixels\tmax_luminance\tnormalized_pixels\n";
        for(const auto& g:labels){
            if(current!=g.image){im=rs::read_pam(dir+"/"+g.image);current=g.image;}
            const auto p=rs::line_glyph_input(im,g,lines.at({g.image,g.line}));
            unsigned alpha=0,bright=0,maxlum=0;
            for(int y=0;y<g.h;++y)for(int x=0;x<g.w;++x){
                const auto* q=&im.rgba[(size_t(g.y+y)*im.w+g.x+x)*4];
                if(!q[3])continue;
                ++alpha;
                unsigned lum=(77u*q[0]+150u*q[1]+29u*q[2])/256;
                maxlum=std::max(maxlum,lum);
                if(lum>=64)++bright;
            }
            auto n=std::count_if(p.begin(),p.end(),[](uint8_t v){return v!=0;});
            if(!n)++empty;
            std::cout<<g.image<<'\t'<<g.index<<'\t'<<g.codepoint<<'\t'<<g.w<<'\t'<<g.h
                     <<'\t'<<alpha<<'\t'<<bright<<'\t'<<maxlum<<'\t'<<n<<'\n';
        }
        std::cerr<<"Glyphs="<<labels.size()<<" empty normalized glyphs="<<empty<<"\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<"rsfontdiag: "<<e.what()<<"\n";return 1;}
}
