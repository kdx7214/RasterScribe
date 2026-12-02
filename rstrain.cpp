#include "rsglyph.h"
#include "rsnormalize.h"
#include <torch/torch.h>
#include <filesystem>
#include <memory>
#include <sstream>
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
// CPU trainer; deterministic epoch ordering and checkpoint at batch boundaries.
int main(int argc,char**argv){
    if(argc<3 || argc>9){std::cerr<<"Usage: rstrain dataset run_directory [epochs [batch_size [max_training_glyphs [seed [autosave_seconds [glyph|line]]]]]]\n";return 1;}
    try{
        std::string dir=fs::absolute(argv[1]).lexically_normal().string();
        fs::path run=argv[2];fs::create_directories(run);
        int epochs=argc>3?std::stoi(argv[3]):10,batch=argc>4?std::stoi(argv[4]):32,limit=argc>5?std::stoi(argv[5]):0;
        unsigned seed=argc>6?std::stoul(argv[6]):42;
        int autosave=argc>7?std::stoi(argv[7]):300;
        std::string mode=argc>8?argv[8]:"glyph";
        int epoch=0;size_t next=0;double total=0;size_t seen=0;
        std::string latest,previous,saved_dir;
        auto state=run/"training.state";
        bool resume=fs::exists(state);
        if(resume){
            std::ifstream f(state);
            if(!(std::getline(f,saved_dir)&& f>>latest>>previous>>epochs>>batch>>limit) || saved_dir!=dir)
                throw std::runtime_error("Invalid state or different dataset");
            // Older state files have no seed or interval; preserve their defaults.
            seed=42;autosave=300;mode="glyph";
            std::string extra;
            std::getline(f,extra);
            std::istringstream settings(extra);
            if(settings>>seed){
                if(!(settings>>autosave))throw std::runtime_error("Invalid saved settings");
                mode="glyph";settings>>mode;
            }
        }else if(fs::exists(run/"final.pt"))
            throw std::runtime_error("Training already completed; choose a new run directory");
        else if(fs::exists(run/"config.txt") || fs::exists(run/"checkpoint_a.pt") || fs::exists(run/"checkpoint_b.pt"))
            throw std::runtime_error("Incomplete run without training.state; preserve files for recovery");
        if(epochs<1||batch<1||limit<0||autosave<1)throw std::runtime_error("Invalid training settings");
        if(mode!="glyph"&&mode!="line")throw std::runtime_error("Invalid preprocessing mode");
        auto labels=rs::read_labels(dir);
        auto lines=rs::line_bounds(labels);
        std::map<unsigned,int64_t> classes;
        for(auto &g:labels)classes.emplace(rs::normalize_codepoint(g.codepoint),0);
        int64_t k=0;for(auto &c:classes)c.second=k++;
        std::map<std::string,bool> validation;
        std::vector<std::string> names;
        for(auto &g:labels)if(validation.emplace(g.image,false).second)names.push_back(g.image);
        if(names.size()<2)throw std::runtime_error("Need at least two images");
        std::mt19937 rng(seed);std::shuffle(names.begin(),names.end(),rng);
        for(size_t i=0;i<std::max(size_t(1),names.size()/5);++i)validation[names[i]]=true;
        std::vector<int64_t> train,val,cl,it;
        std::vector<uint8_t> pixels;
        rs::Image im;std::string current;
        uint64_t fingerprint=14695981039346656037ULL;
        auto hash=[&](uint8_t b){fingerprint=(fingerprint^b)*1099511628211ULL;};
        for(size_t i=0;i<labels.size();++i){
            auto &g=labels[i];
            if(current!=g.image){im=rs::read_pam(dir+"/"+g.image);current=g.image;}
            auto p=mode=="line"?rs::line_glyph_input(im,g,lines.at({g.image,g.line})):rs::glyph_input(im,g);
            if(std::none_of(p.begin(),p.end(),[](uint8_t v){return v!=0;}))throw std::runtime_error("Empty glyph: "+g.image);
            for(auto b:p)hash(b);
            for(auto b:g.image)hash(b);
            for(unsigned v:{g.index,g.codepoint,g.italic,g.line})for(int j=0;j<4;++j)hash(v>>(8*j));
            pixels.insert(pixels.end(),p.begin(),p.end());
            cl.push_back(classes.at(rs::normalize_codepoint(g.codepoint)));it.push_back(g.italic);
            (validation.at(g.image)?val:train).push_back(i);
        }
        std::shuffle(train.begin(),train.end(),rng);
        if(limit && size_t(limit)<train.size())train.resize(limit);
        auto x=torch::from_blob(pixels.data(),{int64_t(labels.size()),1,48,48},torch::kUInt8).clone();
        pixels.clear();pixels.shrink_to_fit();
        auto c=torch::tensor(cl),t=torch::tensor(it);
        torch::manual_seed(seed);torch::set_num_threads(4);
        Net model(classes.size());
        auto opt=std::make_unique<torch::optim::Adam>(model->parameters(),torch::optim::AdamOptions(0.001));
        auto config=run/"config.txt";
        std::ostringstream cfg;
        cfg<<dir<<'\n'<<fingerprint<<'\n'<<epochs<<' '<<batch<<' '<<limit<<"\narchitecture=cnn1 seed="<<seed<<" threads=4\n";
        if(mode=="line")cfg<<"preprocessing=line-v1\n";
        for(auto &p:classes)cfg<<p.first<<' '<<p.second<<'\n';
        if(resume){
            std::ifstream f(config);std::ostringstream old;old<<f.rdbuf();
            if(old.str()!=cfg.str())throw std::runtime_error("Dataset or configuration changed");
        }else{
            std::ofstream f(config);f<<cfg.str();f.close();if(!f)throw std::runtime_error("Config write failed");
            std::ofstream split(run/"split.tsv");split<<"index\tsplit\n";
            for(auto i:train)split<<i<<"\ttrain\n";
            for(auto i:val)split<<i<<"\tvalidation\n";
            split.close();if(!split)throw std::runtime_error("Split write failed");
        }
        auto restore=[&](const std::string &name){
            torch::serialize::InputArchive a,m,o;
            a.load_from((run/name).string());a.read("model",m);a.read("optimizer",o);
            torch::Tensor progress,loss;a.read("progress",progress);a.read("loss",loss);
            int e=progress[0].item<int>(),n=progress[1].item<int64_t>();
            if(e<0||e>epochs||n<0||size_t(n)>train.size())throw std::runtime_error("Invalid checkpoint progress");
            model->load(m);opt->load(o);epoch=e;next=n;seen=next;total=loss.item<double>();
        };
        if(resume){
            try{restore(latest);}catch(const std::exception &){
                if(previous=="-")throw;
                model=Net(classes.size());
                // Reconstruct optimizer with the new model parameters.
                opt=std::make_unique<torch::optim::Adam>(model->parameters(),torch::optim::AdamOptions(0.001));
                restore(previous);latest=previous;previous="-";
                std::cerr<<"Recovered previous checkpoint\n";
            }
        }
        auto save=[&](){
            std::string name=latest=="checkpoint_a.pt"?"checkpoint_b.pt":"checkpoint_a.pt";
            torch::serialize::OutputArchive a,m,o;
            model->save(m);opt->save(o);a.write("model",m);a.write("optimizer",o);
            a.write("progress",torch::tensor({int64_t(epoch),int64_t(next)}));
            a.write("loss",torch::tensor(total,torch::kFloat64));
            a.save_to((run/"checkpoint.tmp").string());
            fs::rename(run/"checkpoint.tmp",run/name);
            std::ofstream f(run/"state.tmp");
            f<<dir<<'\n'<<name<<' '<<(latest.empty()?"-":latest)<<' '<<epochs<<' '<<batch<<' '<<limit<<' '<<seed<<' '<<autosave<<' '<<mode<<'\n';
            f<<"completed_epochs="<<epoch<<" next_glyph="<<next<<" next_batch="<<next/size_t(batch)<<'\n';
            f.close();if(!f)throw std::runtime_error("State write failed");
            fs::rename(run/"state.tmp",state);previous=latest;latest=name;
        };
        std::signal(SIGINT,stop);std::signal(SIGTERM,stop);
        if(!resume)save();
        auto last=std::chrono::steady_clock::now();
        std::cout<<"Training glyphs="<<train.size()<<" validation="<<val.size()<<" classes="<<classes.size()
                 <<" preprocessing="<<mode<<" starting epoch="<<epoch+1<<" next glyph="<<next<<std::endl;
        for(;epoch<epochs&&!stopping;){
            auto order=train;std::mt19937 erng(seed+unsigned(epoch));std::shuffle(order.begin(),order.end(),erng);
            model->train();
            while(next<order.size()&&!stopping){
                auto end=std::min(next+size_t(batch),order.size());
                auto idx=torch::tensor(std::vector<int64_t>(order.begin()+next,order.begin()+end));
                auto out=model->forward(x.index_select(0,idx).to(torch::kFloat32)/255);
                auto loss=torch::nn::functional::cross_entropy(out.first,c.index_select(0,idx))+
                    torch::nn::functional::cross_entropy(out.second,t.index_select(0,idx));
                opt->zero_grad();loss.backward();opt->step();
                total+=loss.item<double>()*(end-next);seen+=end-next;next=end;
                if(std::chrono::steady_clock::now()-last>=std::chrono::seconds(autosave)){save();last=std::chrono::steady_clock::now();std::cout<<"Periodic checkpoint saved: epoch="<<epoch+1<<" next glyph="<<next<<std::endl;}
            }
            if(stopping)break;
            model->eval();torch::NoGradGuard guard;
            int64_t correct=0,italics=0;
            std::ofstream failures(run/("failures_"+std::to_string(epoch+1)+".tsv"));
            failures<<"image\tindex\texpected_original\texpected_normalized\tpredicted\titalic_expected\titalic_predicted\n";
            std::vector<unsigned> codes;for(auto &p:classes)codes.push_back(p.first);
            for(size_t i=0;i<val.size();i+=batch){
                auto end=std::min(i+size_t(batch),val.size());
                auto idx=torch::tensor(std::vector<int64_t>(val.begin()+i,val.begin()+end));
                auto out=model->forward(x.index_select(0,idx).to(torch::kFloat32)/255);
                auto pc=out.first.argmax(1),pi=out.second.argmax(1);
                for(size_t j=i;j<end;++j){
                    auto &g=labels[val[j]];auto pred=codes[pc[j-i].item<int64_t>()];auto ital=pi[j-i].item<int64_t>();
                    auto expected=rs::normalize_codepoint(g.codepoint);
                    correct+=pred==expected;italics+=ital==g.italic;
                    if(pred!=expected||ital!=g.italic)failures<<g.image<<'\t'<<g.index<<'\t'<<g.codepoint<<'\t'<<expected<<'\t'<<pred<<'\t'<<g.italic<<'\t'<<ital<<'\n';
                }
            }
            failures.close();if(!failures)throw std::runtime_error("Failure report write failed");
            std::ostringstream report;report<<"Epoch "<<epoch+1<<" loss="<<total/seen<<" character="<<100.0*correct/val.size()<<"% italic="<<100.0*italics/val.size()<<"%";
            std::cout<<report.str()<<std::endl;
            std::ofstream metrics(run/("epoch_"+std::to_string(epoch+1)+".txt"));metrics<<report.str()<<'\n';metrics.close();
            if(!metrics)throw std::runtime_error("Metrics write failed");
            torch::save(model,(run/("model_"+std::to_string(epoch+1)+".pt")).string());
            ++epoch;next=0;seen=0;total=0;save();
        }
        if(stopping){save();std::cout<<"Checkpoint saved; repeat command to resume\n";return 130;}
        torch::save(model,(run/"final.pt").string());
        fs::remove(state);
        std::cout<<"Training complete\n";
        return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
