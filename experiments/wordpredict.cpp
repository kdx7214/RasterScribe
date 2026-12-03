#include "wordnet.h"
#include <opencv2/imgproc.hpp>
#include <tesseract/baseapi.h>
#include <iostream>
#include <memory>
#include <cmath>
#include <algorithm>
int main(int argc,char** argv){
    if(argc<3){std::cerr<<"Usage: rswordpredict model.pt image.pam ...\n";return 1;}
    tesseract::TessBaseAPI api;
    if(api.Init(nullptr,"eng",tesseract::OEM_LSTM_ONLY))return 1;
    api.SetPageSegMode(tesseract::PSM_SINGLE_BLOCK);
    try{
        torch::set_num_threads(4);
        Net net;torch::load(net,argv[1]);net->eval();torch::NoGradGuard guard;
        for(int i=2;i<argc;++i){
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
                int x=int(std::floor(double(l-pad)/scale)),y=int(std::floor(double(t-pad)/scale));
                cv::Rect rect(x,y,int(std::ceil(double(r-pad)/scale))-x,int(std::ceil(double(b-pad)/scale))-y);
                rect &= cv::Rect(0,0,im.w,im.h);
                if(rect.empty())continue;
                rs::Image crop{rect.width,rect.height,{}};
                for(int yy=rect.y;yy<rect.y+rect.height;++yy){
                    auto p=im.rgba.begin()+(size_t(yy)*im.w+rect.x)*4;
                    crop.rgba.insert(crop.rgba.end(),p,p+rect.width*4);
                }
                auto prob=net->forward(pixels(crop).unsqueeze(0)).softmax(1);
                double italic=prob[0][1].item<double>();
                std::unique_ptr<char[]> label(it->GetUTF8Text(tesseract::RIL_WORD));
                std::cout<<(label?label.get():"")<<'\t'<<(italic>=0.5?"italic":"regular")<<'\t'<<italic<<'\n';
            }while(it->Next(tesseract::RIL_WORD));
            it.reset();api.Clear();
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
