#include "../rsbitmapocr.h"
#include <iostream>
#include <fstream>
#include <filesystem>
#include <sstream>
int main(int argc,char** argv){
    if(argc<3){std::cerr<<"Usage: rsbitmapocr_test tessdata review_queue...\n";return 1;}
    try{
        rs::LineOcr ocr(argv[1]);
        unsigned total=0,exact=0,missing=0;
        for(int q=2;q<argc;++q){
            std::filesystem::path dir(argv[q]);
            std::ifstream queue(dir/"queue.tsv");
            if(!queue)throw std::runtime_error("Cannot open queue");
            std::string row;
            while(std::getline(queue,row)){
                auto tab=row.find('\t');
                if(tab==std::string::npos)throw std::runtime_error("Invalid queue row");
                auto id=row.substr(0,tab);
                std::ifstream gt(dir/(id+".verified.txt"));
                if(!gt){++missing;continue;}
                std::ostringstream ss;ss<<gt.rdbuf();
                auto truth=ss.str();
                for(const std::string tag:{"<i>","</i>"})
                    for(size_t pos=truth.find(tag);pos!=std::string::npos;pos=truth.find(tag,pos))
                        truth.erase(pos,tag.size());
                truth.erase(std::remove(truth.begin(),truth.end(),'\r'),truth.end());
                while(!truth.empty()&&truth.back()=='\n')truth.pop_back();
                auto lines=rs::recognize_bitmap(ocr,rs::read_pam(row.substr(tab+1)));
                std::string result;
                for(size_t i=0;i<lines.size();++i){
                    if(i)result+='\n';
                    result+=lines[i].text;
                }
                ++total;
                if(result==truth)++exact;
                else std::cout<<dir.filename().string()<<"/"<<id<<"\nTruth: ["<<truth<<"]\nOCR: ["<<result<<"]\n";
            }
        }
        std::cout<<"Exact captions: "<<exact<<"/"<<total<<"\nUnverified skipped: "<<missing<<"\n";
        return total?0:1;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
