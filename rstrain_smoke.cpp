#include "rsglyph.h"
#include <torch/torch.h>
#include <filesystem>
#include <iostream>
#include <map>
#include <random>
#include <numeric>
#include <csignal>
#include <chrono>
namespace fs=std::filesystem;
volatile std::sig_atomic_t stopping=0;
void stop(int){stopping=1;}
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
int main(int argc,char**argv){
    if(argc!=2){std::cerr<<"Usage: rstrain dataset\n";return 1;}
    try{
        std::string dir=argv[1];
        auto labels=rs::read_labels(dir);
        std::map<unsigned,int64_t> classes;
        for(auto &g:labels) classes.emplace(g.codepoint,0);
        int64_t k=0;for(auto &c:classes)c.second=k++;
        std::map<std::string,bool> validation;
        std::vector<std::string> names;
        for(auto &g:labels)if(validation.emplace(g.image,false).second)names.push_back(g.image);
        if(names.size()<2)throw std::runtime_error("Need at least two images");
        std::mt19937 rng(42);std::shuffle(names.begin(),names.end(),rng);
        for(size_t i=0;i<std::max(size_t(1),names.size()/5);++i)validation[names[i]]=true;
        std::vector<int64_t> train,val,cl,it;
        std::vector<uint8_t> pixels;
        rs::Image im;std::string current;
        for(size_t i=0;i<labels.size();++i){
            auto &g=labels[i];
            if(current!=g.image){im=rs::read_pam(dir+"/"+g.image);current=g.image;}
            auto p=rs::glyph_input(im,g);
            if(std::none_of(p.begin(),p.end(),[](uint8_t v){return v!=0;}))throw std::runtime_error("Empty glyph: "+g.image);
            pixels.insert(pixels.end(),p.begin(),p.end());
            cl.push_back(classes.at(g.codepoint));it.push_back(g.italic);
            (validation.at(g.image)?val:train).push_back(i);
        }
        auto x=torch::from_blob(pixels.data(),{int64_t(labels.size()),1,48,48},torch::kUInt8).clone();
        auto c=torch::tensor(cl),t=torch::tensor(it);
        torch::manual_seed(42);torch::set_num_threads(4);
        Net model(classes.size());
        torch::optim::Adam opt(model->parameters(),torch::optim::AdamOptions(0.001));
        std::cout<<"Training glyphs="<<train.size()<<" validation="<<val.size()<<" classes="<<classes.size()<<std::endl;
        std::signal(SIGINT,stop);std::signal(SIGTERM,stop);
        for(int epoch=0;epoch<10 && !stopping;++epoch){
            model->train();std::shuffle(train.begin(),train.end(),rng);
            double total=0;size_t seen=0;
            for(size_t i=0;i<train.size()&&!stopping;i+=32){
                auto end=std::min(i+32,train.size());
                auto idx=torch::tensor(std::vector<int64_t>(train.begin()+i,train.begin()+end));
                auto out=model->forward(x.index_select(0,idx).to(torch::kFloat32)/255);
                auto loss=torch::nn::functional::cross_entropy(out.first,c.index_select(0,idx))+
                    torch::nn::functional::cross_entropy(out.second,t.index_select(0,idx));
                opt.zero_grad();loss.backward();opt.step();
                total+=loss.item<double>()*(end-i);seen+=end-i;
            }
            if(stopping)break;
            model->eval();torch::NoGradGuard guard;
            int64_t correct=0,italics=0;
            for(size_t i=0;i<val.size();i+=32){
                auto end=std::min(i+32,val.size());
                auto idx=torch::tensor(std::vector<int64_t>(val.begin()+i,val.begin()+end));
                auto out=model->forward(x.index_select(0,idx).to(torch::kFloat32)/255);
                correct+=out.first.argmax(1).eq(c.index_select(0,idx)).sum().item<int64_t>();
                italics+=out.second.argmax(1).eq(t.index_select(0,idx)).sum().item<int64_t>();
            }
            std::cout<<"Epoch "<<epoch+1<<" loss="<<total/seen<<" character="<<100.0*correct/val.size()
                <<"% italic="<<100.0*italics/val.size()<<"%"<<std::endl;
        }
        // This preliminary smoke test deliberately does not publish a training checkpoint.
        if(stopping){std::cerr<<"Interrupted: preliminary smoke test has no resume support\n";return 130;}
        return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
