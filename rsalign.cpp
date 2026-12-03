#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <codecvt>
#include <locale>
#include <stdexcept>
#include <set>
#include <algorithm>

namespace fs=std::filesystem;
struct Character { char32_t cp; bool italic; };
using Text=std::vector<Character>;
std::string read(const fs::path& p){
    std::ifstream f(p,std::ios::binary);
    if(!f)throw std::runtime_error("Cannot read "+p.string());
    return {std::istreambuf_iterator<char>(f),{}};
}
Text parse(const std::string& s){
    std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t> utf;
    auto u=utf.from_bytes(s);
    Text out; bool italic=false;
    for(size_t i=0;i<u.size();){
        if(u.compare(i,3,U"<i>")==0){
            if(italic)throw std::runtime_error("Nested italics");
            italic=true;i+=3;
        }else if(u.compare(i,4,U"</i>")==0){
            if(!italic)throw std::runtime_error("Unexpected closing tag");
            italic=false;i+=4;
        }else out.push_back({u[i++],italic});
    }
    if(italic)throw std::runtime_error("Unclosed italics");
    return out;
}
bool whitespace(char32_t c){return c==U' '||c==U'\n';}
int main(int argc,char** argv){
    if(argc!=2&&argc!=3){std::cerr<<"Usage: rsalign review_directory [output_directory]\n";return 1;}
    try{
        fs::path dir=argv[1];
        if(!fs::exists(dir/".complete"))throw std::runtime_error("Incomplete queue");
        std::ifstream queue(dir/"queue.tsv");
        if(!queue)throw std::runtime_error("Cannot read queue");
        std::string row;std::set<std::string> ids;
        size_t accepted=0,rejected=0,total=0,chars=0,styles=0;
        std::string pixels;
        std::ostringstream labels;
        labels<<"codepoint\titalic\n";
        if(argc==3&&fs::exists(argv[2]))throw std::runtime_error("Output directory already exists");
        while(std::getline(queue,row)){
            auto tab=row.find('\t');auto id=row.substr(0,tab);
            if(tab==std::string::npos||id.empty()||id.find_first_not_of("0123456789")!=std::string::npos||!ids.insert(id).second)
                throw std::runtime_error("Invalid queue row");
            try{
                auto original=read(dir/(id+".ocr.txt"));
                if(!original.empty()&&original.back()=='\n')original.pop_back();
                auto o=parse(original),v=parse(read(dir/(id+".verified.txt")));
                std::ifstream f(dir/(id+".glyphs.tsv"));
                std::string h;
                if(!std::getline(f,h)||h!="index\tline\tx\ty\tw\th\tcodepoint\titalic\tspace_before")
                    throw std::runtime_error("Invalid glyph header");
                size_t n=0,pos=0;unsigned lastLine=0;
                while(std::getline(f,h)){
                    std::istringstream in(h);
                    unsigned index,line,cp,italic,space;int x,y,w,height;std::string extra;
                    if(!(in>>index>>line>>x>>y>>w>>height>>cp>>italic>>space)||in>>extra||index!=n||italic>1||space>1||w<=0||height<=0||x<0||y<0||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))
                        throw std::runtime_error("Invalid glyph row");
                    if(line!=lastLine){
                        if(!n||line!=lastLine+1||pos>=o.size()||o[pos++].cp!=U'\n')
                            throw std::runtime_error("Line metadata mismatch");
                        lastLine=line;
                    }
                    if(space&&(pos>=o.size()||o[pos++].cp!=U' '))throw std::runtime_error("Space metadata mismatch");
                    if(pos>=o.size()||whitespace(o[pos].cp)||o[pos].cp!=cp||o[pos].italic!=bool(italic))
                        throw std::runtime_error("Prediction metadata mismatch");
                    ++pos;++n;
                }
                if(!n||pos!=o.size()||fs::file_size(dir/(id+".glyphs.bin"))!=n*2304)
                    throw std::runtime_error("Glyph count or binary size mismatch");
                auto stripSpaces=[](Text& text){
                    text.erase(std::remove_if(text.begin(),text.end(),[](const Character& ch){return ch.cp==U' ';}),text.end());
                };
                stripSpaces(o);stripSpaces(v);
                if(o.size()!=v.size())throw std::runtime_error("Nonspace text length changed");
                for(size_t i=0;i<o.size();++i)
                    if((o[i].cp==U'\n'||v[i].cp==U'\n')&&o[i].cp!=v[i].cp)
                        throw std::runtime_error("Line structure changed");
                if(argc==3){
                    auto bytes=read(dir/(id+".glyphs.bin"));
                    if(bytes.size()!=n*2304)throw std::runtime_error("Binary read size mismatch");
                    for(size_t i=0;i<bytes.size();i+=2304)
                        if(bytes.find_first_not_of(char(0),i)==std::string::npos||bytes.find_first_not_of(char(0),i)>=i+2304)
                            throw std::runtime_error("Empty normalized glyph");
                    pixels+=bytes;
                    for(const auto& ch:v)if(!whitespace(ch.cp))labels<<unsigned(ch.cp)<<'\t'<<ch.italic<<'\n';
                }
                size_t c=0,t=0,g=0;
                std::cout<<"Entry "<<id<<": candidate, "<<n<<" glyphs\n";
                for(size_t i=0;i<o.size();++i){
                    if(whitespace(o[i].cp))continue;
                    if(o[i].cp!=v[i].cp||o[i].italic!=v[i].italic)
                        std::cout<<"  glyph "<<g<<" U+"<<std::hex<<unsigned(o[i].cp)<<" -> U+"<<unsigned(v[i].cp)<<std::dec<<" italic "<<o[i].italic<<" -> "<<v[i].italic<<"\n";
                    c+=o[i].cp!=v[i].cp;t+=o[i].italic!=v[i].italic;++g;
                }
                ++accepted;total+=n;chars+=c;styles+=t;
            }catch(const std::exception& e){++rejected;std::cout<<"Entry "<<id<<": rejected: "<<e.what()<<"\n";}
        }
        std::cout<<"Candidate entries="<<accepted<<" Rejected="<<rejected<<" Glyphs="<<total<<" Character corrections="<<chars<<" Italic corrections="<<styles<<"\n";
        if(argc==3&&accepted){
            fs::path out=argv[2];
            if(!fs::create_directory(out))throw std::runtime_error("Cannot create output directory");
            std::ofstream bin(out/"glyphs.bin",std::ios::binary),lab(out/"labels.tsv");
            bin.write(pixels.data(),pixels.size());lab<<labels.str();
            bin.close();lab.close();
            if(!bin||!lab)throw std::runtime_error("Export failed; discard incomplete output directory");
            std::cout<<"Exported "<<total<<" glyphs; excluded "<<rejected<<" entries\n";
        }else if(argc==3)std::cout<<"No export: no usable entries\n";
        return !accepted||(argc==2&&rejected)?1:0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
