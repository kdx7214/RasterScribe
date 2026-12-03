#include "../rsglyph.h"
#include <opencv2/imgproc.hpp>
#include <tesseract/baseapi.h>
#include <iostream>
#include <memory>
#include <cmath>
#include <algorithm>
int main(int argc,char** argv){
    if(argc<2){std::cerr<<"Usage: rsslant image.pam ...\n";return 1;}
    tesseract::TessBaseAPI api;
    if(api.Init(nullptr,"eng",tesseract::OEM_LSTM_ONLY))return 1;
    api.SetPageSegMode(tesseract::PSM_SINGLE_BLOCK);
    try{
        for(int i=1;i<argc;++i){
            auto im=rs::read_pam(argv[i]);
            int scale=im.h<60?3:1,pad=12;
            cv::Mat ink(im.h,im.w,CV_8U,cv::Scalar(0));
            for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)ink.at<unsigned char>(y,x)=255;
            }
            cv::Mat input;
            cv::resize(ink,input,cv::Size(),scale,scale,cv::INTER_NEAREST);
            cv::bitwise_not(input,input);
            cv::copyMakeBorder(input,input,pad,pad,pad,pad,cv::BORDER_CONSTANT,cv::Scalar(255));
            api.SetImage(input.data,input.cols,input.rows,1,input.step);
            api.SetSourceResolution(300);
            if(api.Recognize(nullptr))throw std::runtime_error("Recognition failed");
            std::cout<<"IMAGE\t"<<argv[i]<<'\n';
            std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
            if(it)do{
                int l,t,r,b;
                if(!it->BoundingBox(tesseract::RIL_WORD,&l,&t,&r,&b))continue;
                cv::Rect rect((l-pad)/scale,(t-pad)/scale,(r-l+scale-1)/scale,(b-t+scale-1)/scale);
                rect &= cv::Rect(0,0,im.w,im.h);
                if(rect.empty())continue;
                cv::Mat word=ink(rect);
                double best=-1;int angle=0;
                for(int a=-30;a<=30;++a){
                    double slope=std::tan(a*3.141592653589793/180);
                    std::vector<int> counts(word.cols+2*word.rows+2,0);
                    for(int y=0;y<word.rows;++y)for(int x=0;x<word.cols;++x)
                        if(word.at<unsigned char>(y,x))++counts[x+word.rows+int(std::lround(slope*y))];
                    double score=0;
                    for(int n:counts)score+=double(n)*n;
                    if(score>best){best=score;angle=a;}
                }
                std::unique_ptr<char[]> label(it->GetUTF8Text(tesseract::RIL_WORD));
                std::cout<<(label?label.get():"")<<'\t'<<angle<<'\n';
            }while(it->Next(tesseract::RIL_WORD));
            it.reset();api.Clear();
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
