#pragma once
#include "rsglyph.h"
#include "rslineocr.h"
#include <opencv2/imgproc.hpp>
namespace rs {
inline std::vector<LineOcrResult> recognize_bitmap(LineOcr& ocr,const Image& im){
    cv::Mat ink(im.h,im.w,CV_8U,cv::Scalar(0));
    for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
        const auto* p=&im.rgba[(size_t(y)*im.w+x)*4];
        if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)
            ink.at<unsigned char>(y,x)=255;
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
    int scale=im.h<60?2:1;
    std::vector<LineOcrResult> results;
    for(auto [a,b]:bands){
        cv::Mat input;
        cv::resize(ink.rowRange(a,b),input,cv::Size(),scale,scale,cv::INTER_NEAREST);
        cv::bitwise_not(input,input);
        cv::copyMakeBorder(input,input,12,12,12,12,cv::BORDER_CONSTANT,cv::Scalar(255));
        auto r=ocr(input.data,input.cols,input.rows,int(input.step));
        // Map selected symbol bounds back to original bitmap coordinates.
        auto map_bounds=[&](auto& g){
            g.x=std::clamp((g.x-12)/scale,0,im.w);
            g.right=std::clamp((g.right-12+scale-1)/scale,0,im.w);
            g.y=std::clamp(a+(g.y-12)/scale,a,b);
            g.bottom=std::clamp(a+(g.bottom-12+scale-1)/scale,a,b);
        };
        for(auto& g:r.symbols)map_bounds(g);
        for(auto& g:r.words)map_bounds(g);
        results.push_back(std::move(r));
    }
    return results;
}
}
