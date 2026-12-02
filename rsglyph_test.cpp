#include "rsglyph.h"
#include <iostream>
#include <set>
int main(int argc,char **argv) {
    if(argc<2 || argc>4) {std::cerr<<"Usage: rsglyph_test dataset [preview.pgm [glyph|line]]\n";return 1;}
    try {
        std::string mode=argc==4?argv[3]:"glyph";
        if(mode!="glyph"&&mode!="line")throw std::runtime_error("Invalid preprocessing mode");
        auto labels=rs::read_labels(argv[1]);
        auto lines=rs::line_bounds(labels);
        rs::Image im;
        std::string current;
        size_t empty=0,italic=0,images=0;
        std::set<unsigned> classes;
        for(size_t i=0;i<labels.size();++i) {
            const auto &g=labels[i];
            if(current!=g.image) {
                im=rs::read_pam(std::string(argv[1])+"/"+g.image);
                current=g.image;++images;
            }
            auto pixels=mode=="line"?rs::line_glyph_input(im,g,lines.at({g.image,g.line})):rs::glyph_input(im,g);
            if(std::none_of(pixels.begin(),pixels.end(),[](uint8_t p){return p!=0;})) ++empty;
            italic+=g.italic;classes.insert(g.codepoint);
            if(i==0 && argc>=3) {
                std::ofstream out(argv[2],std::ios::binary);
                out<<"P5\n48 48\n255\n";
                out.write(reinterpret_cast<const char*>(pixels.data()),pixels.size());
                if(!out) throw std::runtime_error("Preview write failed");
            }
        }
        std::cout<<"Images="<<images<<" glyphs="<<labels.size()<<" classes="<<classes.size()
                 <<" regular="<<labels.size()-italic<<" italic="<<italic<<" preprocessing="<<mode<<" empty="<<empty<<'\n';
        return empty?1:0;
    } catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
