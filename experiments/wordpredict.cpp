#include "wordnet.h"
#include <opencv2/imgproc.hpp>
#include <tesseract/baseapi.h>
#include <iostream>
#include <memory>
#include <cmath>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <cstdlib>
namespace fs = std::filesystem;
int main(int argc,char** argv){
    if(argc<3){std::cerr<<"Usage: rswordpredict model.pt [--review new_directory] image.pam ...\n";return 1;}
    bool review=std::string(argv[2])=="--review";
    if(review && argc<5)return 1;
    tesseract::TessBaseAPI api;
    if(api.Init(nullptr,"eng",tesseract::OEM_LSTM_ONLY))return 1;
    int small_scale=3;
    if(const char* s=std::getenv("RS_OCR_SCALE")){
        if(std::string(s)=="2")small_scale=2;
        else if(std::string(s)!="3"){std::cerr<<"RS_OCR_SCALE must be 2 or 3\n";return 1;}
    }
    const char* blacklist=std::getenv("RS_OCR_BLACKLIST");
    if(blacklist && !api.SetVariable("tessedit_char_blacklist",blacklist)){
        std::cerr<<"Cannot set OCR blacklist\n";return 1;
    }
    bool lines=false;
    if(const char* v=std::getenv("RS_OCR_LINES")){
        if(std::string(v)=="1")lines=true;
        else if(std::string(v)!="0"){std::cerr<<"RS_OCR_LINES must be 0 or 1\n";return 1;}
    }
    api.SetPageSegMode(lines?tesseract::PSM_SINGLE_LINE:tesseract::PSM_SINGLE_BLOCK);
    try{
        torch::set_num_threads(4);
        Net net;torch::load(net,argv[1]);net->eval();torch::NoGradGuard guard;
        fs::path dir;
        std::ofstream queue;
        if(review){
            dir=argv[3];
            if(!fs::create_directory(dir))throw std::runtime_error("Review directory already exists");
            queue.open(dir/"queue.tsv");
            if(!queue)throw std::runtime_error("Cannot write queue");
        }
        for(int i=review?4:2;i<argc;++i){
            std::string formatted;
            bool active=false, first=true;
            auto im=rs::read_pam(argv[i]);
            int scale=im.h<60?small_scale:1,pad=12;
            cv::Mat ink(im.h,im.w,CV_8U,cv::Scalar(0));
            for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)ink.at<unsigned char>(y,x)=255;
            }
            std::vector<std::pair<int,int>> bands;
            if(lines){
                for(int y=0;y<im.h;){
                    if(!cv::countNonZero(ink.row(y))){++y;continue;}
                    int start=y++;
                    while(y<im.h && cv::countNonZero(ink.row(y)))++y;
                    if(!bands.empty()){
                        auto& prev=bands.back();
                        int a=prev.second-prev.first,b=y-start;
                        int large=std::max(a,b),small=std::min(a,b);
                        if(5*small<=large && 10*(start-prev.second)<=large){
                            prev.second=y;continue;
                        }
                    }
                    bands.emplace_back(start,y);
                }
            }else bands.emplace_back(0,im.h);
            std::cout<<"IMAGE\t"<<argv[i]<<'\n';
            for(const auto& band:bands){
            if(lines && !first){
                if(active)formatted+="</i>";
                active=false;formatted+='\n';first=true;
            }
            cv::Mat input;
            cv::resize(ink.rowRange(band.first,band.second),input,cv::Size(),scale,scale,cv::INTER_NEAREST);
            cv::bitwise_not(input,input);
            cv::copyMakeBorder(input,input,pad,pad,pad,pad,cv::BORDER_CONSTANT,cv::Scalar(255));
            api.SetImage(input.data,input.cols,input.rows,1,input.step);
            api.SetSourceResolution(300);
            if(api.Recognize(nullptr))throw std::runtime_error("Recognition failed");
            std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
            if(it)do{
                int l,t,r,b;
                if(!it->BoundingBox(tesseract::RIL_WORD,&l,&t,&r,&b))continue;
                int x=int(std::floor(double(l-pad)/scale)),y=int(std::floor(double(t-pad)/scale))+band.first;
                cv::Rect rect(x,y,int(std::ceil(double(r-pad)/scale))-x,int(std::ceil(double(b-pad)/scale))+band.first-y);
                rect &= cv::Rect(0,band.first,im.w,band.second-band.first);
                if(rect.empty())continue;
                rs::Image crop{rect.width,rect.height,{}};
                for(int yy=rect.y;yy<rect.y+rect.height;++yy){
                    auto p=im.rgba.begin()+(size_t(yy)*im.w+rect.x)*4;
                    crop.rgba.insert(crop.rgba.end(),p,p+rect.width*4);
                }
                auto prob=net->forward(pixels(crop).unsqueeze(0)).softmax(1);
                double italic=prob[0][1].item<double>();
                std::unique_ptr<char[]> label(it->GetUTF8Text(tesseract::RIL_WORD));
                if(review && label && label[0]){
                    bool newline=!first && it->IsAtBeginningOf(tesseract::RIL_TEXTLINE);
                    if(newline){
                        if(active)formatted+="</i>";
                        active=false;formatted+='\n';
                    }else if(!first){
                        if(active && italic<0.5){formatted+="</i>";active=false;}
                        formatted+=' ';
                    }
                    if((italic>=0.5)!=active){formatted+=italic>=0.5?"<i>":"</i>";active=!active;}
                    formatted+=label.get();first=false;
                }
                std::cout<<(label?label.get():"")<<'\t'<<(italic>=0.5?"italic":"regular")<<'\t'<<italic<<'\n';
            }while(it->Next(tesseract::RIL_WORD));
            it.reset();api.Clear();
            }
            if(review){
                if(active)formatted+="</i>";
                auto name=fs::absolute(argv[i]).string();
                if(name.find_first_of("\t\r\n")!=std::string::npos)throw std::runtime_error("Invalid image path");
                int id=i-3;
                std::ofstream out(dir/(std::to_string(id)+".ocr.txt"));
                out<<formatted<<'\n';out.close();
                if(!out)throw std::runtime_error("Cannot write OCR text");
                queue<<id<<'\t'<<name<<'\n';
                if(!queue)throw std::runtime_error("Cannot write queue");
            }
        }
        if(review){
            queue.close();if(!queue)throw std::runtime_error("Cannot close queue");
            std::ofstream model(dir/"model.txt");
            model<<fs::absolute(argv[1]).string()<<"\nTesseract + word CNN\nsmall_scale="<<small_scale<<"\nblacklist="<<(blacklist?blacklist:"")<<"\nline_mode="<<lines<<"\n";model.close();
            if(!model)throw std::runtime_error("Cannot write model info");
            std::ofstream done(dir/".complete");done.close();
            if(!done)throw std::runtime_error("Cannot mark queue complete");
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
