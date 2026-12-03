#include "../rsglyph.h"
#include <opencv2/imgproc.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
#include <set>
#include <codecvt>
#include <locale>
#include <algorithm>
namespace fs=std::filesystem;
struct Glyph {int cp,it,line,x,y,w,h;};
using Glyphs=std::map<int,Glyph>;
std::vector<std::string> fields(const std::string& s){
    std::vector<std::string> f;std::istringstream in(s);std::string v;
    while(std::getline(in,v,'\t'))f.push_back(v);
    return f;
}
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void check(std::ofstream& f){f.close();require(bool(f),"Output write failed");}
int main(int argc,char** argv){
    try{
        require(argc==4,"Usage: rssyntheticlines source new_output pilot|all");
        fs::path src=argv[1],dst=argv[2];std::string mode=argv[3];
        require(mode=="pilot"||mode=="all","Invalid mode");
        std::ifstream labels(src/"labels.tsv"),glyphs(src/"glyphs.tsv");
        require(bool(labels)&&bool(glyphs),"Cannot open manifests");
        std::string row;std::getline(glyphs,row);
        require(row=="image\ttext_index\tcodepoint\titalic\tline\tx\ty\tw\th","Invalid glyph header");
        std::map<std::string,Glyphs> index;
        while(std::getline(glyphs,row)){
            auto f=fields(row);require(f.size()==9,"Invalid glyph row");
            Glyph g{std::stoi(f[2]),std::stoi(f[3]),std::stoi(f[4]),std::stoi(f[5]),std::stoi(f[6]),std::stoi(f[7]),std::stoi(f[8])};
            require(index[f[0]].emplace(std::stoi(f[1]),g).second,"Duplicate glyph index");
        }
        require(!glyphs.bad(),"Glyph read failed");
        std::getline(labels,row);
        require(row=="image\tfont_id\tpixel_size\ttext\titalic_mask\titalic_font_id\temboldened\ttext_source\tlines\talignment\tprofile","Invalid label header");
        require(fs::create_directory(dst),"Output directory must be new");
        std::ofstream manifest(dst/"lines.tsv"),reject(dst/"rejected.tsv");
        manifest<<"image\tsource\tline\ty0\ty1\tscale\tprofile\ttext_source\titalic_mask\n";
        reject<<"source\treason\n";
        std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t> utf;
        std::set<std::string> seen;
        size_t total=0,accepted=0,rejected=0,exported=0,ordinal=0;
        while(std::getline(labels,row)){
            ++ordinal;auto f=fields(row);require(f.size()==11,"Invalid label row");
            if(mode=="pilot"&&ordinal>100&&f[0]!="sample_366.pam"&&f[0]!="sample_3936.pam"&&f[0]!="sample_14589.pam"&&f[0]!="sample_23579.pam")continue;
            ++total;require(seen.insert(f[0]).second,"Duplicate caption");
            std::vector<std::u32string> lines;
            std::vector<std::string> masks;
            std::vector<int> lo,hi;
            cv::Mat ink;int scale=1;
            try{
                auto& gs=index.at(f[0]);auto encoded=utf.from_bytes(f[3]);
                int n=std::stoi(f[8]);require(n>=1&&n<=3,"Invalid line count");
                lines.resize(n);masks.resize(n);lo.assign(n,0x7fffffff);hi.assign(n,-1);
                int pos=0,l=0;size_t used=0;
                for(size_t j=0;j<encoded.size();++j,++pos){
                    require(size_t(pos)<f[4].size(),"Short italic mask");
                    auto it=gs.find(pos);char32_t c=encoded[j];char m=f[4][pos];
                    require(m=='0'||m=='1',"Invalid italic mask");
                    if(c==U'\\'&&j+1<encoded.size()&&encoded[j+1]==U'n'&&it==gs.end()){
                        ++j;++l;require(l<n,"Too many lines");continue;
                    }
                    require(l<n,"Invalid line");
                    if(c==U' ')require(it==gs.end(),"Space has glyph");
                    else{
                        require(it!=gs.end(),"Missing glyph");auto g=it->second;
                        require(g.cp==int(c)&&g.it==m-'0'&&g.line==l,"Glyph metadata mismatch");
                        require(g.x>=0&&g.y>=0&&g.w>0&&g.h>0,"Invalid glyph geometry");
                        lo[l]=std::min(lo[l],g.y);hi[l]=std::max(hi[l],g.y+g.h);++used;
                    }
                    lines[l]+=c;masks[l]+=m;
                }
                require(l+1==n&&size_t(pos)==f[4].size()&&used==gs.size(),"Label count mismatch");
                auto im=rs::read_pam((src/f[0]).string());
                ink=cv::Mat(im.h,im.w,CV_8U,cv::Scalar(0));scale=im.h<60?2:1;
                for(auto& entry:gs){auto g=entry.second;require(g.x+g.w<=im.w&&g.y+g.h<=im.h,"Glyph outside raster");}
                for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                    auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                    if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)ink.at<unsigned char>(y,x)=255;
                }
                for(int k=0;k<n;++k){
                    require(!lines[k].empty()&&lo[k]<hi[k]&&hi[k]<=im.h,"Empty or invalid line");
                    require(k==0||hi[k-1]<=lo[k],"Overlapping glyph bands");
                    require(cv::countNonZero(ink.rowRange(lo[k],hi[k]))>0,"Empty foreground");
                }
                for(int y=0;y<im.h;++y){
                    bool covered=false;for(int k=0;k<n;++k)covered|=y>=lo[k]&&y<hi[k];
                    require(covered||!cv::countNonZero(ink.row(y)),"Foreground outside glyph bands");
                }
            }catch(const std::exception& e){reject<<f[0]<<'\t'<<e.what()<<'\n';++rejected;continue;}
            for(size_t k=0;k<lines.size();++k){
                cv::Mat input;cv::resize(ink.rowRange(lo[k],hi[k]),input,cv::Size(),scale,scale,cv::INTER_NEAREST);
                cv::bitwise_not(input,input);cv::copyMakeBorder(input,input,12,12,12,12,cv::BORDER_CONSTANT,cv::Scalar(255));
                auto name=fs::path(f[0]).stem().string()+"_"+std::to_string(k+1);
                std::ofstream pgm(dst/(name+".pgm"),std::ios::binary);
                pgm<<"P5\n"<<input.cols<<" "<<input.rows<<"\n255\n";
                for(int y=0;y<input.rows;++y)pgm.write(reinterpret_cast<const char*>(input.ptr(y)),input.cols);
                check(pgm);
                std::ofstream gt(dst/(name+".gt.txt"),std::ios::binary);gt<<utf.to_bytes(lines[k])<<'\n';check(gt);
                std::ofstream box(dst/(name+".box"),std::ios::binary);
                auto bounds=[&](){box<<" 0 0 "<<input.cols<<" "<<input.rows<<" 0\n";};
                for(auto c:lines[k]){box<<utf.to_bytes(c);bounds();}
                box<<'\t';bounds();check(box);
                manifest<<name<<".pgm\t"<<f[0]<<'\t'<<k+1<<'\t'<<lo[k]<<'\t'<<hi[k]<<'\t'<<scale<<'\t'<<f[10]<<'\t'<<f[7]<<'\t'<<masks[k]<<'\n';
                ++exported;
            }
            ++accepted;
        }
        require(!labels.bad(),"Label read failed");
        check(manifest);check(reject);std::ofstream done(dst/".complete");check(done);
        std::cout<<"Selected captions: "<<total<<"\nAccepted captions: "<<accepted<<"\nRejected captions: "<<rejected<<"\nExported lines: "<<exported<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
