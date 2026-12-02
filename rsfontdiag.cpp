#include "rsglyph.h"
#include <iostream>
#include <iomanip>
#include <filesystem>
#include <map>
#include <set>

static void raster_stats(const std::string& dir){
    std::map<unsigned,size_t> palette;
    size_t images=0,visible=0,bright=0,partial=0,mid=0,edges=0,area=0;
    std::map<int,size_t> heights, horizontal, vertical;
    uint64_t alpha_sum=0, foreground_alpha=0;
    size_t alpha_bins[5]={}, lum_bins[4]={}, thresholds[4]={};
    for(const auto& entry:std::filesystem::directory_iterator(dir)){
        if(!entry.is_regular_file()||entry.path().extension()!=".pam")continue;
        auto im=rs::read_pam(entry.path().string());
        ++images;
        area+=size_t(im.w)*im.h;
        std::vector<bool> rows(im.h,false);
        auto fg=[&](int x,int y){
            if(x<0||y<0||x>=im.w||y>=im.h)return false;
            const auto* p=&im.rgba[(size_t(y)*im.w+x)*4];
            return p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64;
        };
        for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
            const auto* p=&im.rgba[(size_t(y)*im.w+x)*4];
            if(!p[3])continue;
            ++visible;
            unsigned a=p[3], l=(77u*p[0]+150u*p[1]+29u*p[2])/256;
            alpha_sum+=a;
            ++alpha_bins[a<16?0:a<64?1:a<192?2:a<255?3:4];
            ++lum_bins[l/64];
            for(unsigned i=0;i<4;++i)if(l>=32+64*i)++thresholds[i];
            ++palette[(unsigned(p[0])<<24)|(unsigned(p[1])<<16)|(unsigned(p[2])<<8)|p[3]];
            if(p[3]<255)++partial;
            if(!fg(x,y))continue;
            ++bright;rows[y]=true;foreground_alpha+=a;
            if((77u*p[0]+150u*p[1]+29u*p[2])/256<192)++mid;
            if(!fg(x-1,y)||!fg(x+1,y)||!fg(x,y-1)||!fg(x,y+1))++edges;
        }
        for(int y=0;y<im.h;++y){
            int n=0;
            for(int x=0;x<=im.w;++x){if(fg(x,y))++n;else if(n){++horizontal[n];n=0;}}
        }
        for(int x=0;x<im.w;++x){
            int n=0;
            for(int y=0;y<=im.h;++y){if(fg(x,y))++n;else if(n){++vertical[n];n=0;}}
        }
        int run=0;
        for(bool row:rows){if(row)++run;else if(run){++heights[run];run=0;}}
        if(run)++heights[run];
    }
    if(!images)throw std::runtime_error("No PAM images in "+dir);
    auto pct=[](size_t n,size_t d){return d?100.0*n/d:0.0;};
    std::cout<<std::fixed<<std::setprecision(2)
        <<"Directory: "<<dir<<"\nImages: "<<images
        <<"\nVisible pixels: "<<visible<<"\nForeground / image area (%): "<<pct(bright,area)
        <<"\nForeground / visible (%): "<<pct(bright,visible)
        <<"\nPartial alpha / visible (%): "<<pct(partial,visible)
        <<"\nMid luminance / foreground (%): "<<pct(mid,bright)
        <<"\nBoundary / foreground (%): "<<pct(edges,bright)
        <<"\nDistinct visible RGBA values: "<<palette.size()<<"\n";
    std::vector<std::pair<unsigned,size_t>> colors(palette.begin(),palette.end());
    std::sort(colors.begin(),colors.end(),[](const auto& a,const auto& b){return a.second>b.second;});
    std::cout<<"Top RGBA colors (hex, pixel count):\n";
    for(size_t i=0;i<std::min<size_t>(10,colors.size());++i)
        std::cout<<std::hex<<std::setw(8)<<std::setfill('0')<<colors[i].first<<std::dec<<std::setfill(' ')<<'\t'<<colors[i].second<<'\n';
    std::cout<<"Foreground row-run heights (pixels:count):\n";
    for(const auto& h:heights)std::cout<<h.first<<':'<<h.second<<' ';
    std::cout<<"\nAlpha bins / visible (%) [1-15,16-63,64-191,192-254,255]:";
    for(auto n:alpha_bins)std::cout<<' '<<pct(n,visible);
    std::cout<<"\nLuminance bins / visible (%) [0-63,64-127,128-191,192-255]:";
    for(auto n:lum_bins)std::cout<<' '<<pct(n,visible);
    std::cout<<"\nThreshold foreground / visible (%) [32,96,160,224]:";
    for(auto n:thresholds)std::cout<<' '<<pct(n,visible);
    std::cout<<"\nAlpha-weighted visible / image (%): "<<(area?100.0*alpha_sum/255.0/area:0)
             <<"\nAlpha-weighted foreground / visible (%): "<<(alpha_sum?100.0*foreground_alpha/alpha_sum:0)<<'\n';
    auto report_runs=[&](const char* name,const std::map<int,size_t>& runs){
        uint64_t count=0,pixels=0;
        for(auto p:runs){count+=p.second;pixels+=uint64_t(p.first)*p.second;}
        std::cout<<name<<" mean run (pixels): "<<(count?double(pixels)/count:0)<<'\n';
        std::cout<<name<<" run lengths (pixels:count):";
        for(auto p:runs)std::cout<<' '<<p.first<<':'<<p.second;
        std::cout<<'\n';
    };
    report_runs("Horizontal foreground",horizontal);
    report_runs("Vertical foreground",vertical);
}

int main(int argc,char** argv) {
    if(argc==3&&std::string(argv[1])=="--raster"){
        try{raster_stats(argv[2]);return 0;}
        catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }
    if(argc!=2){std::cerr<<"Usage: rsfontdiag dataset | --raster directory\n";return 1;}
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
