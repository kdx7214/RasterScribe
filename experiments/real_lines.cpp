#include "../rsglyph.h"
#include <opencv2/imgproc.hpp>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <set>
namespace fs=std::filesystem;
std::vector<std::string> chars(const std::string& s){
    std::vector<std::string> out;
    for(size_t i=0;i<s.size();){
        unsigned c=(unsigned char)s[i];
        int n=c<128?1:c>=194&&c<=223?2:c>=224&&c<=239?3:c>=240&&c<=244?4:0;
        if(!n||i+n>s.size())throw std::runtime_error("Invalid UTF-8");
        unsigned cp=c & (n==1?127:n==2?31:n==3?15:7);
        for(int j=1;j<n;++j){
            unsigned b=(unsigned char)s[i+j];
            if((b&192)!=128)throw std::runtime_error("Invalid UTF-8 continuation");
            cp=(cp<<6)|(b&63);
        }
        if((n==3&&cp<2048)||(n==4&&cp<65536)||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||cp<32||cp==127)
            throw std::runtime_error("Invalid or control character");
        out.push_back(s.substr(i,n));i+=n;
    }
    return out;
}
std::vector<std::string> truth(std::string s){
    std::string plain;bool italic=false;
    for(size_t i=0;i<s.size();){
        if(s.compare(i,3,"<i>")==0){if(italic)throw std::runtime_error("Nested italic");italic=true;i+=3;}
        else if(s.compare(i,4,"</i>")==0){if(!italic)throw std::runtime_error("Unbalanced italic");italic=false;i+=4;}
        else if(s[i]=='\r'&&i+1<s.size()&&s[i+1]=='\n')++i;
        else plain+=s[i++];
    }
    if(italic)throw std::runtime_error("Unclosed italic");
    if(!plain.empty()&&plain.back()=='\n')plain.pop_back();
    std::vector<std::string> lines;
    std::istringstream in(plain);std::string line;
    while(std::getline(in,line)){
        if(line.empty()||line.front()==' '||line.back()==' ')throw std::runtime_error("Empty line or edge spaces");
        chars(line);lines.push_back(line);
    }
    if(lines.empty()||(!plain.empty()&&plain.back()=='\n'))throw std::runtime_error("Empty transcription or trailing blank line");
    return lines;
}
void check(std::ofstream& out){out.close();if(!out)throw std::runtime_error("Output write failed");}
int main(int argc,char** argv){
    try{
        if(argc<3)throw std::runtime_error("Usage: rsreallines new_output_directory review_directory [review_directory ...]");
        fs::path dst=argv[1];
        if(!fs::create_directory(dst))throw std::runtime_error("Output directory must be new");
        std::ofstream manifest(dst/"lines.tsv"),reject(dst/"rejected.tsv");
        manifest<<"image\tqueue\tid\tsource\tline\ty0\ty1\tscale\n";
        reject<<"queue\tid\tsource\treason\n";
        size_t accepted=0,rejected=0,missing=0,total=0,lines=0;
        std::set<fs::path> seen;
        for(int q=2;q<argc;++q){
            auto src=fs::canonical(argv[q]);
            if(!fs::exists(src/".complete"))throw std::runtime_error("Incomplete queue");
            std::ifstream queue(src/"queue.tsv");
            if(!queue)throw std::runtime_error("Cannot open queue");
            std::set<std::string> ids;std::string row;
            while(std::getline(queue,row)){
                auto tab=row.find('\t');
                if(tab==std::string::npos)throw std::runtime_error("Invalid queue row");
                auto id=row.substr(0,tab);
                if(id.empty()||id.find_first_not_of("0123456789")!=std::string::npos||!ids.insert(id).second)throw std::runtime_error("Invalid or duplicate ID");
                auto source=fs::path(row.substr(tab+1));
                ++total;
                if(!fs::exists(src/(id+".verified.txt"))){++missing;continue;}
                std::ifstream verified(src/(id+".verified.txt"),std::ios::binary);
                if(!verified)throw std::runtime_error("Cannot open verified text");
                std::ostringstream ss;ss<<verified.rdbuf();
                if(verified.bad())throw std::runtime_error("Cannot read verified text");
                std::vector<std::string> labels;
                auto skip=[&](const std::string& why){reject<<src.string()<<'\t'<<id<<'\t'<<source.string()<<'\t'<<why<<'\n';++rejected;};
                try{labels=truth(ss.str());}catch(const std::exception& e){skip(e.what());continue;}
                if(!seen.insert(fs::canonical(source)).second){skip("Duplicate source path");continue;}
                auto im=rs::read_pam(source.string());
                cv::Mat ink(im.h,im.w,CV_8U,cv::Scalar(0));
                for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                    auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                    if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)ink.at<unsigned char>(y,x)=255;
                }
                std::vector<std::pair<int,int>> bands;
                for(int y=0;y<im.h;){
                    if(!cv::countNonZero(ink.row(y))){++y;continue;}
                    int start=y++;
                    while(y<im.h&&cv::countNonZero(ink.row(y)))++y;
                    if(!bands.empty()){
                        auto& prev=bands.back();
                        int a=prev.second-prev.first,b=y-start;
                        int large=std::max(a,b),small=std::min(a,b);
                        if(5*small<=large&&10*(start-prev.second)<=large){prev.second=y;continue;}
                    }
                    bands.emplace_back(start,y);
                }
                if(bands.size()!=labels.size()){skip("Raster bands "+std::to_string(bands.size())+" vs text lines "+std::to_string(labels.size()));continue;}
                int scale=im.h<60?2:1;
                for(size_t l=0;l<bands.size();++l){
                    auto [a,b]=bands[l];cv::Mat input;
                    cv::resize(ink.rowRange(a,b),input,cv::Size(),scale,scale,cv::INTER_NEAREST);
                    cv::bitwise_not(input,input);
                    cv::copyMakeBorder(input,input,12,12,12,12,cv::BORDER_CONSTANT,cv::Scalar(255));
                    auto name="q"+std::to_string(q-1)+"_"+id+"_"+std::to_string(l+1);
                    std::ofstream pgm(dst/(name+".pgm"),std::ios::binary);
                    pgm<<"P5\n"<<input.cols<<" "<<input.rows<<"\n255\n";
                    for(int y=0;y<input.rows;++y)pgm.write(reinterpret_cast<const char*>(input.ptr(y)),input.cols);
                    check(pgm);
                    std::ofstream gt(dst/(name+".gt.txt"),std::ios::binary);
                    gt<<labels[l]<<'\n';check(gt);
                    std::ofstream box(dst/(name+".box"),std::ios::binary);
                    auto bounds=[&](){box<<" 0 0 "<<input.cols<<" "<<input.rows<<" 0\n";};
                    for(const auto& c:chars(labels[l])){box<<c;bounds();}
                    box<<'\t';bounds();check(box);
                    manifest<<name<<".pgm\t"<<src.string()<<'\t'<<id<<'\t'<<source.string()<<'\t'<<l+1<<'\t'<<a<<'\t'<<b<<'\t'<<scale<<'\n';
                    ++lines;
                }
                ++accepted;
            }
            if(queue.bad())throw std::runtime_error("Queue read failed");
        }
        check(manifest);check(reject);
        std::ofstream done(dst/".complete");check(done);
        std::cout<<"Queue entries: "<<total<<"\nUnverified skipped: "<<missing<<"\nAccepted captions: "<<accepted<<"\nRejected captions: "<<rejected<<"\nExported lines: "<<lines<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
