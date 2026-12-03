#include "../rslineocr.h"
#include <opencv2/imgcodecs.hpp>
#include <fstream>
#include <iostream>
#include <filesystem>
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"Usage: rslineocr_test tessdata validation_list\n";return 1;}
    try{
        rs::LineOcr ocr(argv[1]);
        std::ifstream list(argv[2]);
        if(!list) throw std::runtime_error("Cannot open list");
        unsigned total=0,exact=0,p7=0,p13=0;
        std::string path;
        while(std::getline(list,path)){
            if(path.empty())continue;
            std::filesystem::path p(path);
            p.replace_extension(".pgm");
            auto im=cv::imread(p.string(),cv::IMREAD_GRAYSCALE);
            if(im.empty())throw std::runtime_error("Cannot read "+p.string());
            auto r=ocr(im.data,im.cols,im.rows,int(im.step));
            p.replace_extension(".gt.txt");
            std::ifstream gt(p);
            std::string truth;
            if(!std::getline(gt,truth))throw std::runtime_error("Cannot read "+p.string());
            ++total;
            if(r.psm==7)++p7;else ++p13;
            if(r.text==truth)++exact;
            else std::cout<<p.filename().string()<<" PSM "<<r.psm<<" confidence "<<r.confidence
                <<"\nTruth: ["<<truth<<"]\nOCR:   ["<<r.text<<"]\n";
        }
        std::cout<<"Exact: "<<exact<<"/"<<total<<"\nSelected PSM7: "<<p7
                 <<"\nSelected PSM13: "<<p13<<"\n";
        return total?0:1;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
