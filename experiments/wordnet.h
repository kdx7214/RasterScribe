#pragma once
#include "../rsglyph.h"
#include <torch/torch.h>
struct NetImpl:torch::nn::Module{
    torch::nn::Sequential layers;
    NetImpl(){
        layers=register_module("layers",torch::nn::Sequential(
            torch::nn::Conv2d(torch::nn::Conv2dOptions(1,16,3).padding(1)),
            torch::nn::ReLU(),torch::nn::MaxPool2d(2),
            torch::nn::Conv2d(torch::nn::Conv2dOptions(16,32,3).padding(1)),
            torch::nn::ReLU(),torch::nn::MaxPool2d(2),
            torch::nn::Conv2d(torch::nn::Conv2dOptions(32,64,3).padding(1)),
            torch::nn::ReLU(),
            torch::nn::AdaptiveAvgPool2d(torch::nn::AdaptiveAvgPool2dOptions({4,8})),
            torch::nn::Flatten(),torch::nn::Linear(64*4*8,64),
            torch::nn::ReLU(),torch::nn::Linear(64,2)));
    }
    torch::Tensor forward(torch::Tensor x){return layers->forward(x);}
};
TORCH_MODULE(Net);
inline torch::Tensor pixels(const rs::Image& im){
    // Fit without changing aspect ratio; retain foreground on downsampling.
    constexpr int H=48,W=256;
    double scale=std::min(44.0/im.h,252.0/im.w);
    int w=std::max(1,int(std::round(im.w*scale))),h=std::max(1,int(std::round(im.h*scale)));
    auto x=torch::zeros({1,H,W});
    auto p=x.accessor<float,3>();
    int left=(W-w)/2,top=(H-h)/2;
    auto ink=[&](int a,int b){
        auto q=&im.rgba[(size_t(b)*im.w+a)*4];
        return q[3]&&(77u*q[0]+150u*q[1]+29u*q[2])/256>=64;
    };
    for(int b=0;b<h;++b)for(int a=0;a<w;++a)
        p[0][top+b][left+a]=ink(std::min(im.w-1,int((a+0.5)*im.w/w)),std::min(im.h-1,int((b+0.5)*im.h/h)));
    if(scale<1)for(int b=0;b<im.h;++b)for(int a=0;a<im.w;++a)
        if(ink(a,b))p[0][top+int((b+0.5)*h/im.h)][left+int((a+0.5)*w/im.w)]=1;
    return x;
}
