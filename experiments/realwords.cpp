#include "../rsglyph.h"
#include <opencv2/imgproc.hpp>
#include <tesseract/baseapi.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <cmath>
namespace fs=std::filesystem;
struct Word{std::string text;int format=-1;cv::Rect rect;};
using Lines=std::vector<std::vector<Word>>;
Lines parse(const std::string& s){
    Lines lines(1);Word w;bool italic=false;
    auto flush=[&](){if(!w.text.empty()){lines.back().push_back(w);w=Word{};}};
    for(size_t i=0;i<s.size();){
        if(s.compare(i,3,"<i>")==0){if(italic)throw std::runtime_error("Nested italic");italic=true;i+=3;continue;}
        if(s.compare(i,4,"</i>")==0){if(!italic)throw std::runtime_error("Unbalanced italic");italic=false;i+=4;continue;}
        char c=s[i++];
        if(c==' '||c=='\t'||c=='\r'||c=='\n'){flush();if(c=='\n')lines.emplace_back();continue;}
        int f=italic?1:0;
        if(w.format==-1)w.format=f;else if(w.format!=f)w.format=2;
        w.text+=c;
    }
    flush();if(italic)throw std::runtime_error("Unclosed italic");
    if(lines.back().empty())lines.pop_back();
    return lines;
}
int main(int argc,char** argv){
    try{
        if(argc!=3)throw std::runtime_error("Usage: rsrealwords review_directory new_output_directory");
        fs::path src=argv[1],dst=argv[2];
        if(!fs::exists(src/".complete"))throw std::runtime_error("Incomplete review");
        std::ifstream queue(src/"queue.tsv");
        if(!queue)throw std::runtime_error("Cannot open queue");
        tesseract::TessBaseAPI api;
        if(api.Init(nullptr,"eng",tesseract::OEM_LSTM_ONLY))throw std::runtime_error("OCR init failed");
        if(!api.SetVariable("tessedit_char_blacklist","|"))throw std::runtime_error("Blacklist failed");
        api.SetPageSegMode(tesseract::PSM_SINGLE_BLOCK);
        if(!fs::create_directory(dst))throw std::runtime_error("Output directory must be new");
        std::ofstream manifest(dst/"words.tsv");
        manifest<<"image\tcaption\tfont_id\titalic_font_id\tprofile\tformat\tfirst_index\tlast_index\n";
        int count[2]={},captions=0,accepted=0,rejected=0,mixed=0;
        std::string row;
        while(std::getline(queue,row)){
            auto tab=row.find('\t');
            if(tab==std::string::npos)throw std::runtime_error("Invalid queue row");
            auto id=row.substr(0,tab);
            if(id.empty()||id.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("Invalid ID");
            std::ifstream verified(src/(id+".verified.txt"));
            if(!verified)throw std::runtime_error("Missing verified entry "+id);
            std::ostringstream ss;ss<<verified.rdbuf();
            auto truth=parse(ss.str());
            auto im=rs::read_pam(row.substr(tab+1));
            int scale=im.h<60?2:1,pad=12;
            cv::Mat ink(im.h,im.w,CV_8U,cv::Scalar(0)),input;
            for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)ink.at<unsigned char>(y,x)=255;
            }
            cv::resize(ink,input,cv::Size(),scale,scale,cv::INTER_NEAREST);
            cv::bitwise_not(input,input);
            cv::copyMakeBorder(input,input,pad,pad,pad,pad,cv::BORDER_CONSTANT,cv::Scalar(255));
            api.SetImage(input.data,input.cols,input.rows,1,input.step);api.SetSourceResolution(300);
            if(api.Recognize(nullptr))throw std::runtime_error("OCR failed");
            Lines found(1);
            std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
            if(it)do{
                int l,t,r,b;
                std::unique_ptr<char[]> label(it->GetUTF8Text(tesseract::RIL_WORD));
                if(!label||!label[0]||!it->BoundingBox(tesseract::RIL_WORD,&l,&t,&r,&b))continue;
                if(!found.back().empty()&&it->IsAtBeginningOf(tesseract::RIL_TEXTLINE))found.emplace_back();
                int x=int(std::floor(double(l-pad)/scale)),y=int(std::floor(double(t-pad)/scale));
                cv::Rect rect(x,y,int(std::ceil(double(r-pad)/scale))-x,int(std::ceil(double(b-pad)/scale))-y);
                rect &= cv::Rect(0,0,im.w,im.h);
                found.back().push_back({label.get(),-1,rect});
            }while(it->Next(tesseract::RIL_WORD));
            it.reset();api.Clear();++captions;
            if(found.size()!=truth.size()){++rejected;continue;}
            int index=0;
            for(size_t l=0;l<truth.size();++l){
                bool same=found[l].size()==truth[l].size();
                if(same)for(size_t j=0;j<truth[l].size();++j)
                    if(found[l][j].text!=truth[l][j].text||found[l][j].rect.empty())same=false;
                if(!same){++rejected;continue;}
                ++accepted;
                for(size_t j=0;j<truth[l].size();++j){
                    int f=truth[l][j].format;
                    if(f==2){++mixed;continue;}
                    auto r=found[l][j].rect;
                    auto name="real_"+id+"_"+std::to_string(++index)+".pam";
                    std::ofstream out(dst/name,std::ios::binary);
                    out<<"P7\nWIDTH "<<r.width<<"\nHEIGHT "<<r.height<<"\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n";
                    for(int y=r.y;y<r.y+r.height;++y)
                        out.write(reinterpret_cast<const char*>(&im.rgba[(size_t(y)*im.w+r.x)*4]),r.width*4);
                    out.close();if(!out)throw std::runtime_error("Crop write failed");
                    manifest<<name<<"\treal_"<<id<<"\t0\t0\treal\t"<<(f?"italic":"regular")<<"\t0\t0\n";
                    ++count[f];
                }
            }
        }
        manifest.close();if(!manifest||queue.bad())throw std::runtime_error("Manifest failure");
        std::cout<<"Captions: "<<captions<<"\nAccepted lines: "<<accepted<<"\nRejected lines or captions: "<<rejected<<"\nMixed words skipped: "<<mixed<<"\nRegular: "<<count[0]<<"\nItalic: "<<count[1]<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
