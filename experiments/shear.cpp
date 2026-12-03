#include "../rsglyph.h"
#include <tesseract/baseapi.h>
#include <iostream>
#include <memory>
#include <opencv2/imgproc.hpp>
#include <cmath>
int main(int argc,char** argv){
    if(argc!=4){std::cerr<<"Usage: rsshear angle before|after image.pam\n";return 1;}
    try{
        tesseract::TessBaseAPI api;
        const char* vars[]={"load_system_dawg","load_freq_dawg"};
        const char* vals[]={"0","0"};
        std::vector<std::string> names(vars,vars+2),values(vals,vals+2);
        if(api.Init(nullptr,"eng",tesseract::OEM_LSTM_ONLY,nullptr,0,&names,&values,false))
            throw std::runtime_error("Tesseract initialization failed");
        api.SetPageSegMode(tesseract::PSM_SINGLE_BLOCK);
        double angle=std::stod(argv[1]);
        std::string mode=argv[2];
        if(!std::isfinite(angle)||std::abs(angle)>30||(mode!="before"&&mode!="after"))throw std::runtime_error("Invalid angle or mode");
        for(int i=3;i<argc;++i){
            auto im=rs::read_pam(argv[i]);
            int scale=im.h<60?3:1;
            cv::Mat ink(im.h,im.w,CV_8U,cv::Scalar(255));
            for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)ink.at<unsigned char>(y,x)=0;
            }
            auto upscale=[&](){if(scale>1)cv::resize(ink,ink,cv::Size(),scale,scale,cv::INTER_NEAREST);};
            if(mode=="after")upscale();
            double slope=std::tan(angle*3.141592653589793/180);
            int extra=int(std::ceil(std::abs(slope)*(ink.rows-1)));
            if(angle!=0){
                cv::Mat corrected;
                cv::Matx23d transform(1,slope,slope<0?extra:0,0,1,0);
                cv::warpAffine(ink,corrected,transform,cv::Size(ink.cols+extra,ink.rows),cv::INTER_LINEAR,cv::BORDER_CONSTANT,cv::Scalar(255));
                ink=corrected;
            }
            if(mode=="before")upscale();
            cv::copyMakeBorder(ink,ink,12,12,12,12,cv::BORDER_CONSTANT,cv::Scalar(255));
            api.SetImage(ink.data,ink.cols,ink.rows,1,ink.step);
            api.SetSourceResolution(300);
            if(api.Recognize(nullptr))throw std::runtime_error("Recognition failed");
            std::unique_ptr<char[]> txt(api.GetUTF8Text());
            if(txt)std::cout<<txt.get();
            api.Clear();
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
