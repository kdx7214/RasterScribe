#include "../rsglyph.h"
#include <torch/torch.h>
#include <filesystem>
#include <iostream>
#include <random>
#include <set>

#include "wordnet.h"
struct Sample{std::string image,caption;int label;torch::Tensor pixels;};
int main(int argc,char** argv){
    try{
        if(argc!=4 && argc!=8)throw std::runtime_error("Usage: rswordtrain words_directory new_run_directory epochs [--finetune model.pt original_split.tsv real_words_directory]");
        bool fine=argc==8;
        if(fine && std::string(argv[4])!="--finetune")throw std::runtime_error("Invalid option");
        int epochs=std::stoi(argv[3]);
        if(epochs<1)throw std::runtime_error("Invalid epochs");
        torch::manual_seed(42);torch::set_num_threads(4);
        std::mt19937 rng(42);
        std::string src=argv[1],dst=argv[2],row;
        std::ifstream in(src+"/words.tsv");
        if(!std::getline(in,row)||row!="image\tcaption\tfont_id\titalic_font_id\tprofile\tformat\tfirst_index\tlast_index")
            throw std::runtime_error("Invalid word manifest");
        std::vector<Sample> samples;
        std::set<std::string> captions;
        while(std::getline(in,row)){
            std::istringstream s(row);
            std::string image,caption,font,italic_font,profile,format,first,last,extra;
            if(!(s>>image>>caption>>font>>italic_font>>profile>>format>>first>>last)||(s>>extra))
                throw std::runtime_error("Invalid word row");
            if(format=="mixed")continue;
            if(format!="regular"&&format!="italic")throw std::runtime_error("Invalid format");
            samples.push_back({image,caption,format=="italic",pixels(rs::read_pam(src+"/"+image))});
            captions.insert(caption);
        }
        if(in.bad()||captions.size()<2)throw std::runtime_error("Insufficient data");
        std::vector<std::string> order(captions.begin(),captions.end());
        std::shuffle(order.begin(),order.end(),rng);
        std::set<std::string> held(order.begin(),order.begin()+std::max(size_t(1),order.size()/5));
        std::vector<size_t> train,val;
        int tc[2]={},vc[2]={};
        for(size_t i=0;i<samples.size();++i){
            bool v=held.count(samples[i].caption);
            (v?val:train).push_back(i);
            ++(v?vc:tc)[samples[i].label];
        }
        if(train.empty()||val.empty()||!tc[0]||!tc[1]||!vc[0]||!vc[1])throw std::runtime_error("Invalid split");
        if(fine){
            std::ifstream old(argv[6]);std::string line;
            if(!std::getline(old,line)||line!="image\tcaption\tsplit\titalic")throw std::runtime_error("Invalid original split");
            for(const auto& sample:samples){
                std::string expected=sample.image+"\t"+sample.caption+"\t"+(held.count(sample.caption)?"validation":"train")+"\t"+std::to_string(sample.label);
                if(!std::getline(old,line)||line!=expected)throw std::runtime_error("Original split mismatch");
            }
            if(std::getline(old,line)||old.bad())throw std::runtime_error("Original split mismatch");
        }
        if(!std::filesystem::create_directory(dst))throw std::runtime_error("Run directory must be new");
        std::ofstream split(dst+"/split.tsv");
        split<<"image\tcaption\tsplit\titalic\n";
        for(const auto& s:samples)split<<s.image<<'\t'<<s.caption<<'\t'<<(held.count(s.caption)?"validation":"train")<<'\t'<<s.label<<'\n';
        split.close();if(!split)throw std::runtime_error("Split write failed");
        std::cout<<"Train regular="<<tc[0]<<" italic="<<tc[1]<<" validation regular="<<vc[0]<<" italic="<<vc[1]<<std::endl;
        std::vector<size_t> synthetic=train,real;
        if(fine){
            std::string root=argv[7];
            std::ifstream ri(root+"/words.tsv");
            if(!std::getline(ri,row)||row!="image\tcaption\tfont_id\titalic_font_id\tprofile\tformat\tfirst_index\tlast_index")throw std::runtime_error("Invalid real manifest");
            int rc[2]={};
            while(std::getline(ri,row)){
                std::istringstream ss(row);
                std::string image,caption,font,italic_font,profile,format,first,last,extra;
                if(!(ss>>image>>caption>>font>>italic_font>>profile>>format>>first>>last)||(ss>>extra))throw std::runtime_error("Invalid real row");
                if(format=="mixed")continue;
                if(format!="regular"&&format!="italic")throw std::runtime_error("Invalid real format");
                real.push_back(samples.size());++rc[format=="italic"];
                samples.push_back({image,caption,format=="italic",pixels(rs::read_pam(root+"/"+image))});
            }
            if(ri.bad()||!rc[0]||!rc[1]||synthetic.size()<4*real.size())throw std::runtime_error("Insufficient replay data");
            std::cout<<"Real regular="<<rc[0]<<" italic="<<rc[1]<<" synthetic replay per epoch="<<4*real.size()<<std::endl;
            std::ofstream settings(dst+"/finetune.txt");
            settings<<argv[5]<<'\n'<<argv[6]<<'\n'<<root<<"\nlearning_rate=0.0001\nreal_fraction=0.2\n";
            settings.close();if(!settings)throw std::runtime_error("Settings write failed");
        }
        Net net;
        if(fine)torch::load(net,argv[5]);
        torch::optim::Adam opt(net->parameters(),torch::optim::AdamOptions(fine?0.0001:0.001));
        auto batch=[&](const std::vector<size_t>& ids,size_t a){
            std::vector<torch::Tensor> x;std::vector<int64_t> y;
            for(size_t j=a;j<std::min(a+32,ids.size());++j){
                x.push_back(samples[ids[j]].pixels);y.push_back(samples[ids[j]].label);
            }
            return std::make_pair(torch::stack(x),torch::tensor(y,torch::kInt64));
        };
        double best=-1;
        for(int e=1;e<=epochs;++e){
            if(fine){
                std::shuffle(synthetic.begin(),synthetic.end(),rng);
                train=real;
                train.insert(train.end(),synthetic.begin(),synthetic.begin()+4*real.size());
            }
            net->train();std::shuffle(train.begin(),train.end(),rng);
            double loss=0;
            for(size_t a=0;a<train.size();a+=32){
                auto b=batch(train,a);opt.zero_grad();
                auto l=torch::nn::functional::cross_entropy(net->forward(b.first),b.second);
                l.backward();opt.step();loss+=l.item<double>()*b.second.size(0);
            }
            net->eval();torch::NoGradGuard guard;
            int correct[2]={};
            for(size_t a=0;a<val.size();a+=32){
                auto b=batch(val,a);auto p=net->forward(b.first).argmax(1);
                for(int c=0;c<2;++c)correct[c]+=(p.eq(b.second)&b.second.eq(c)).sum().item<int>();
            }
            double acc=100.0*(correct[0]+correct[1])/val.size();
            std::cout<<"Epoch "<<e<<" loss="<<loss/train.size()<<" validation="<<acc
                <<"% regular="<<100.0*correct[0]/vc[0]<<"% italic="<<100.0*correct[1]/vc[1]<<"%"<<std::endl;
            torch::save(net,dst+"/model_"+std::to_string(e)+".pt");
            if(acc>best){best=acc;torch::save(net,dst+"/best.pt");}
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
