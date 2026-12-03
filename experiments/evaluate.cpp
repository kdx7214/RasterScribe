#include <algorithm>
#include <codecvt>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <vector>
namespace fs=std::filesystem;
using U=std::u32string;
static U read(const fs::path& p){
    std::ifstream f(p,std::ios::binary);
    if(!f)throw std::runtime_error("Cannot read "+p.string());
    std::string s((std::istreambuf_iterator<char>(f)),{});
    for(auto tag:{"<i>","</i>"})
        for(size_t pos;(pos=s.find(tag))!=std::string::npos;)s.erase(pos,std::string(tag).size());
    if(!s.empty()&&s.back()=='\n')s.pop_back();
    return std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t>{}.from_bytes(s);
}
template<class T> static size_t distance(const T& a,const T& b){
    std::vector<size_t> d(b.size()+1);
    for(size_t j=0;j<d.size();++j)d[j]=j;
    for(size_t i=0;i<a.size();++i){
        size_t prev=d[0]++;
        for(size_t j=0;j<b.size();++j){
            size_t old=d[j+1];
            d[j+1]=std::min({d[j+1]+1,d[j]+1,prev+(a[i]!=b[j])});
            prev=old;
        }
    }
    return d.back();
}
static U compact(U s){
    s.erase(std::remove_if(s.begin(),s.end(),[](char32_t c){return c==U' '||c==U'\n'||c==U'\t'||c==U'\r';}),s.end());
    return s;
}
static std::vector<U> words(const U& s){
    std::vector<U> out;U w;
    for(auto c:s){
        if(c==U' '||c==U'\n'||c==U'\t'||c==U'\r'){
            if(!w.empty()){out.push_back(w);w.clear();}
        }else w+=c;
    }
    if(!w.empty())out.push_back(w);
    return out;
}
int main(int argc,char** argv){
    if(argc<3){std::cerr<<"Usage: rsevaluate verified_queue prediction_directory ...\n";return 1;}
    try{
        fs::path ref=argv[1];
        for(int k=2;k<argc;++k){
            std::ifstream q(ref/"queue.tsv");
            if(!q)throw std::runtime_error("Cannot read queue");
            size_t n=0,exact=0,lines=0,ce=0,cn=0,ne=0,nn=0,we=0,wn=0;
            std::string row;
            while(std::getline(q,row)){
                auto id=row.substr(0,row.find('\t'));
                auto a=read(ref/(id+".verified.txt")),b=read(fs::path(argv[k])/(id+".ocr.txt"));
                auto ac=compact(a),bc=compact(b);
                auto aw=words(a),bw=words(b);
                ++n;exact+=a==b;
                lines+=std::count(a.begin(),a.end(),U'\n')==std::count(b.begin(),b.end(),U'\n');
                ce+=distance(a,b);cn+=a.size();
                ne+=distance(ac,bc);nn+=ac.size();
                we+=distance(aw,bw);wn+=aw.size();
            }
            if(!n||!cn||!nn||!wn)throw std::runtime_error("Empty benchmark");
            std::cout<<argv[k]<<"\n"<<std::fixed<<std::setprecision(2)
                <<"Captions: "<<n<<"\nExact text: "<<exact<<"/"<<n
                <<"\nMatching line counts: "<<lines<<"/"<<n
                <<"\nCER: "<<100.0*ce/cn<<"% ("<<ce<<"/"<<cn<<")"
                <<"\nNonwhitespace CER: "<<100.0*ne/nn<<"% ("<<ne<<"/"<<nn<<")"
                <<"\nWER: "<<100.0*we/wn<<"% ("<<we<<"/"<<wn<<")\n\n";
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
