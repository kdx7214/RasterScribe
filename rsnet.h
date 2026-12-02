#pragma once
#include <torch/torch.h>
struct NetImpl:torch::nn::Module {
    torch::nn::Sequential features{nullptr};
    torch::nn::Linear chars{nullptr},italic{nullptr};
    NetImpl(int n){
        features=register_module("features",torch::nn::Sequential(
            torch::nn::Conv2d(torch::nn::Conv2dOptions(1,16,3).padding(1)),torch::nn::ReLU(),torch::nn::MaxPool2d(2),
            torch::nn::Conv2d(torch::nn::Conv2dOptions(16,32,3).padding(1)),torch::nn::ReLU(),torch::nn::MaxPool2d(2),
            torch::nn::Conv2d(torch::nn::Conv2dOptions(32,64,3).padding(1)),torch::nn::ReLU(),torch::nn::MaxPool2d(2),
            torch::nn::Flatten(),torch::nn::Linear(64*6*6,128),torch::nn::ReLU()));
        chars=register_module("chars",torch::nn::Linear(128,n));
        italic=register_module("italic",torch::nn::Linear(128,2));
    }
    std::pair<torch::Tensor,torch::Tensor> forward(torch::Tensor x){
        auto f=features->forward(x);return {chars(f),italic(f)};
    }
};
TORCH_MODULE(Net);
