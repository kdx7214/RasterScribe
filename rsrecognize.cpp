#include "rsnet.h"
#include "rsglyph.h"
#include "rsnormalize.h"
#include <filesystem>
#include <iostream>
#include <set>
#include <codecvt>
#include <locale>
#include <cstdlib>
namespace fs=std::filesystem;
struct Component {
    int x,y,right,bottom;
    std::vector<int> pixels;
};
static std::vector<Component> components(const rs::Image& im,int top,int bottom){
    std::vector<int> seen(size_t(im.w)*(bottom-top));
    auto ink=[&](int x,int y){
        const auto* p=&im.rgba[(size_t(y)*im.w+x)*4];
        return p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64;
    };
    std::vector<Component> result;
    for(int y=top;y<bottom;++y)for(int x=0;x<im.w;++x){
        int pos=(y-top)*im.w+x;
        if(seen[pos]||!ink(x,y))continue;
        Component c{x,y,x+1,y+1,{pos}};
        seen[pos]=1;
        for(size_t i=0;i<c.pixels.size();++i){
            int px=c.pixels[i]%im.w,py=top+c.pixels[i]/im.w;
            c.x=std::min(c.x,px);c.right=std::max(c.right,px+1);
            c.y=std::min(c.y,py);c.bottom=std::max(c.bottom,py+1);
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                int nx=px+dx,ny=py+dy;
                if(nx<0||nx>=im.w||ny<top||ny>=bottom)continue;
                int n=(ny-top)*im.w+nx;
                if(!seen[n]&&ink(nx,ny)){seen[n]=1;c.pixels.push_back(n);}
            }
        }
        result.push_back(std::move(c));
    }
    // Attach small detached marks to nearby taller bodies.
    int height=bottom-top;
    for(size_t i=0;i<result.size();++i){
        auto& a=result[i];
        if(a.pixels.empty()||a.bottom-a.y>std::max(2,height/4))continue;
        size_t best=result.size();int score=1000000;
        for(size_t j=0;j<result.size();++j){
            auto& b=result[j];
            if(i==j||b.pixels.empty()||b.bottom-b.y<height/3)continue;
            if(a.bottom>b.y)continue;
            int gap=b.y-a.bottom;
            int dx=std::abs(a.x+a.right-b.x-b.right);
            if(gap>height/3||dx>std::max(4,b.right-b.x))continue;
            int cost=dx+2*gap;
            if(cost<score){score=cost;best=j;}
        }
        if(best<result.size()){
            auto& b=result[best];
            b.x=std::min(b.x,a.x);b.right=std::max(b.right,a.right);
            b.y=std::min(b.y,a.y);b.bottom=std::max(b.bottom,a.bottom);
            b.pixels.insert(b.pixels.end(),a.pixels.begin(),a.pixels.end());a.pixels.clear();
        }
    }
    // Experimental lower-dot and vertically paired punctuation attachment.
    if(const char* mode=std::getenv("RS_PUNCT_MERGE");mode&&std::string(mode)=="1"){
        for(size_t i=0;i<result.size();++i){
            auto& a=result[i];
            int ah=a.bottom-a.y,aw=a.right-a.x;
            if(a.pixels.empty()||ah>std::max(2,height/4)||aw>std::max(2,height/4))continue;
            size_t best=result.size();int score=1000000;
            for(size_t j=0;j<result.size();++j){
                auto& b=result[j];
                if(i==j||b.pixels.empty()||b.bottom>a.y)continue;
                int bh=b.bottom-b.y,bw=b.right-b.x;
                int gap=a.y-b.bottom;
                int dx=std::abs(a.x+a.right-b.x-b.right);
                if(gap>height/2||bw>std::max(aw*3,height/2))continue;
                bool tall=bh>=height/3&&gap<=std::max(2,height/5)
                    &&std::min(a.right,b.right)>std::max(a.x,b.x);
                bool pair=bh<=std::max(2,height/3)&&bw<=std::max(2,height/4)
                    &&dx<=std::max(2,height/4)&&bw<=2*aw&&aw<=2*bw
                    &&gap>=std::max(1,height/10);
                if(!tall&&!pair)continue;
                int cost=dx+gap;
                if(cost<score){score=cost;best=j;}
            }
            if(best<result.size()){
                auto& b=result[best];
                b.x=std::min(b.x,a.x);b.right=std::max(b.right,a.right);
                b.y=std::min(b.y,a.y);b.bottom=std::max(b.bottom,a.bottom);
                b.pixels.insert(b.pixels.end(),a.pixels.begin(),a.pixels.end());
                a.pixels.clear();
            }
        }
    }
    result.erase(std::remove_if(result.begin(),result.end(),[](const Component& c){return c.pixels.empty();}),result.end());
    std::stable_sort(result.begin(),result.end(),[](const Component& a,const Component& b){return a.x+a.right<b.x+b.right;});
    return result;
}
int main(int argc,char**argv){
    if(argc<4 || (argc>4 && std::string(argv[3])!="--images" && std::string(argv[3])!="--gaps" && std::string(argv[3])!="--components" && std::string(argv[3])!="--review")){std::cerr<<"Usage: rsrecognize model.pt config.txt dataset OR rsrecognize model.pt config.txt --images|--gaps|--components image.pam ... OR rsrecognize model.pt config.txt --review new_queue image.pam ...\n";return 1;}
    try{
        std::ifstream cfg(argv[2]);
        std::string row;
        for(int i=0;i<3;++i)if(!std::getline(cfg,row))throw std::runtime_error("Invalid config");
        if(!std::getline(cfg,row)||row.rfind("architecture=cnn1 ",0)!=0)
            throw std::runtime_error("Unsupported architecture");
        bool line=false;
        std::vector<unsigned> codes;
        while(std::getline(cfg,row)){
            if(row=="preprocessing=line-v1"&&codes.empty()){line=true;continue;}
            std::istringstream in(row);
            unsigned cp;size_t idx;std::string extra;
            if(!(in>>cp>>idx)||idx!=codes.size()||cp>0x10ffff||(in>>extra))
                throw std::runtime_error("Invalid class mapping");
            codes.push_back(cp);
        }
        if(codes.empty())throw std::runtime_error("Empty vocabulary");
        torch::set_num_threads(4);
        Net model(codes.size());
        torch::load(model,std::string(argv[1]));
        model->eval();torch::NoGradGuard guard;
        if(std::string(argv[3])=="--review" || std::string(argv[3])=="--images" || std::string(argv[3])=="--gaps" || std::string(argv[3])=="--components"){
            bool review=std::string(argv[3])=="--review";
            bool cc=review || std::string(argv[3])=="--components";
            bool gaps=std::string(argv[3])=="--gaps";
            if(argc<5)throw std::runtime_error("No images supplied");
            std::wstring_convert<std::codecvt_utf8<char32_t>,char32_t> utf8;
            fs::path queue;
            std::ofstream manifest;
            if(review){
                if(argc<6)throw std::runtime_error("Review requires a new directory and images");
                queue=argv[4];
                if(!fs::create_directory(queue))throw std::runtime_error("Review directory already exists");
                manifest.open(queue/"queue.tsv");
                std::ofstream metadata(queue/"model.txt");
                metadata<<fs::absolute(argv[1]).string()<<'\n'<<fs::absolute(argv[2]).string()<<"\ncomponents"<<(std::getenv("RS_PUNCT_MERGE")&&std::string(std::getenv("RS_PUNCT_MERGE"))=="1"?"+punct-v1":"")<<"\n";
                metadata.close();
                if(!manifest||!metadata)throw std::runtime_error("Cannot write review metadata");
            }
            for(int arg=review?5:4;arg<argc;++arg){
                std::ofstream initial, glyphIndex, glyphPixels;
                unsigned glyphNumber=0, lineNumber=0;
                std::string id=std::to_string(arg-4);
                if(review){
                    initial.open(queue/(id+".ocr.txt"),std::ios::binary);
                    glyphIndex.open(queue/(id+".glyphs.tsv"));
                    glyphPixels.open(queue/(id+".glyphs.bin"),std::ios::binary);
                    if(!initial||!glyphIndex||!glyphPixels)throw std::runtime_error("Cannot create review files");
                    glyphIndex<<"index\tline\tx\ty\tw\th\tcodepoint\titalic\tspace_before\n";
                }
                std::ostream& output=review?static_cast<std::ostream&>(initial):std::cout;
                auto im=rs::read_pam(argv[arg]);
                auto ink=[&](int x,int y){
                    const auto* p=&im.rgba[(size_t(y)*im.w+x)*4];
                    return p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64;
                };
                std::vector<int> rows(im.h);
                for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x)rows[y]+=ink(x,y);
                if(!review)output<<argv[arg]<<'\n';
                for(int top=0;top<im.h;){
                    if(!rows[top]){++top;continue;}
                    int bottom=top+1;
                    // Bridge small blank row gaps, e.g. detached accents.
                    int bridge=std::max(1,im.h/40);
                    for(int y=bottom;y<im.h&&y-bottom<=bridge;++y)if(rows[y])bottom=y+1;
                    std::vector<int> cols(im.w);
                    for(int x=0;x<im.w;++x)for(int y=top;y<bottom;++y)cols[x]+=ink(x,y);
                    std::vector<rs::GlyphLabel> glyphs;
                    std::vector<Component> parts;
                    if(cc){
                        parts=components(im,top,bottom);
                        for(auto& c:parts)glyphs.push_back({argv[arg],0,0,0,0,c.x,c.y,c.right-c.x,c.bottom-c.y});
                    }else for(int x=0;x<im.w;){
                        if(!cols[x]){++x;continue;}
                        int right=x+1;while(right<im.w&&cols[right])++right;
                        int a=bottom,b=top;
                        for(int i=x;i<right;++i)for(int y=top;y<bottom;++y)if(ink(i,y)){a=std::min(a,y);b=std::max(b,y+1);}
                        glyphs.push_back({argv[arg],0,0,0,0,x,a,right-x,b-a});
                        x=right;
                    }
                    if(!glyphs.empty()){
                        rs::LineBounds bounds{top,bottom,0};
                        for(auto& g:glyphs)bounds.max_width=std::max(bounds.max_width,g.w);
                        std::vector<uint8_t> pixels;
                        for(size_t k=0;k<glyphs.size();++k){
                            auto g=glyphs[k];
                            rs::Image isolated;
                            if(cc){
                                isolated.w=g.w;isolated.h=bottom-top;
                                isolated.rgba.resize(size_t(isolated.w)*isolated.h*4);
                                for(int pos:parts[k].pixels){
                                    int x=pos%im.w-g.x,y=pos/im.w;
                                    auto* p=&isolated.rgba[(size_t(y)*isolated.w+x)*4];
                                    p[0]=p[1]=p[2]=p[3]=255;
                                }
                                g.x=0;g.y-=top;
                            }
                            const auto& source=cc?isolated:im;
                            auto b=cc?rs::LineBounds{0,bottom-top,bounds.max_width}:bounds;
                            auto p=line?rs::line_glyph_input(source,g,b):rs::glyph_input(source,g);
                            pixels.insert(pixels.end(),p.begin(),p.end());
                        }
                        auto input=torch::from_blob(pixels.data(),{int64_t(glyphs.size()),1,48,48},torch::kUInt8).to(torch::kFloat32)/255;
                        auto out=model->forward(input);
                        auto pc=out.first.argmax(1),pi=out.second.argmax(1);
                        if(gaps){
                            output<<"Line height="<<bottom-top<<"\ncharacter\tx\twidth\tgap\titalic\n";
                            for(size_t i=0;i<glyphs.size();++i){
                                const auto& g=glyphs[i];
                                output<<utf8.to_bytes(char32_t(codes.at(pc[i].item<int64_t>())))<<'\t'<<g.x<<'\t'<<g.w<<'\t';
                                if(i)output<<g.x-glyphs[i-1].x-glyphs[i-1].w;else output<<"-";
                                output<<'\t'<<pi[i].item<int64_t>()<<'\n';
                            }
                        }
                        std::vector<int> positive;
                        for(size_t i=1;i<glyphs.size();++i){
                            int gap=glyphs[i].x-glyphs[i-1].x-glyphs[i-1].w;
                            if(gap>0)positive.push_back(gap);
                        }
                        int threshold=std::max(2,(2*(bottom-top)+4)/5);
                        if(positive.size()>=4){
                            std::sort(positive.begin(),positive.end());
                            double median=(double(positive[(positive.size()-1)/2])+positive[positive.size()/2])/2;
                            threshold=int(std::ceil(std::max({2.0,2.5*median,0.18*(bottom-top)})));
                        }
                        if(gaps)output<<"Spacing threshold="<<threshold<<'\n';
                        bool italic=false;
                        int prev=-1;
                        for(size_t i=0;i<glyphs.size();++i){
                            auto& g=glyphs[i];
                            bool space=prev>=0&&g.x-prev>=threshold;
                            if(space)output<<' ';
                            if(review){
                                glyphIndex<<glyphNumber++<<'\t'<<lineNumber<<'\t'<<g.x<<'\t'<<g.y<<'\t'<<g.w<<'\t'<<g.h<<'\t'<<codes.at(pc[i].item<int64_t>())<<'\t'<<pi[i].item<int64_t>()<<'\t'<<space<<'\n';
                                glyphPixels.write(reinterpret_cast<const char*>(pixels.data()+i*48*48),48*48);
                            }
                            bool next=pi[i].item<int64_t>()!=0;
                            if(next!=italic){output<<(next?"<i>":"</i>");italic=next;}
                            output<<utf8.to_bytes(char32_t(codes.at(pc[i].item<int64_t>())));
                            prev=g.x+g.w;
                        }
                        if(italic)output<<"</i>";
                        output<<'\n';
                        ++lineNumber;
                    }
                    top=bottom;
                }
                if(review){
                    initial.close();glyphIndex.close();glyphPixels.close();
                    if(!initial||!glyphIndex||!glyphPixels)throw std::runtime_error("Cannot save review files");
                    auto path=fs::absolute(argv[arg]).string();
                    if(path.find_first_of("\t\r\n")!=std::string::npos)throw std::runtime_error("Unsupported image path");
                    manifest<<id<<'\t'<<path<<'\n';
                    if(!manifest)throw std::runtime_error("Cannot save review list");
                }
            }
            if(review){
                manifest.close();
                if(!manifest)throw std::runtime_error("Cannot finish review list");
                std::ofstream complete(queue/".complete");
                complete.close();
                if(!complete)throw std::runtime_error("Cannot finish review queue");
                std::cout<<"Review images="<<argc-5<<'\n';
            }
            return 0;
        }
        std::string dir=argv[3];
        auto labels=rs::read_labels(dir);
        auto lines=rs::line_bounds(labels);
        std::ifstream split(fs::path(argv[2]).parent_path()/"split.tsv");
        if(!std::getline(split,row)||row!="index\tsplit")throw std::runtime_error("Invalid split");
        std::vector<size_t> val;
        std::set<size_t> used;
        size_t idx;std::string kind;
        while(split>>idx>>kind){
            if(idx>=labels.size()||!used.insert(idx).second||(kind!="train"&&kind!="validation"))
                throw std::runtime_error("Invalid split row");
            if(kind=="validation")val.push_back(idx);
        }
        if(val.empty())throw std::runtime_error("No validation glyphs");
        rs::Image im;std::string current;
        size_t correct=0,italics=0,both=0;
        for(size_t i=0;i<val.size();i+=32){
            size_t end=std::min(i+32,val.size());
            std::vector<uint8_t> pixels;
            for(size_t j=i;j<end;++j){
                const auto& g=labels[val[j]];
                if(current!=g.image){im=rs::read_pam(dir+"/"+g.image);current=g.image;}
                auto p=line?rs::line_glyph_input(im,g,lines.at({g.image,g.line})):rs::glyph_input(im,g);
                pixels.insert(pixels.end(),p.begin(),p.end());
            }
            auto x=torch::from_blob(pixels.data(),{int64_t(end-i),1,48,48},torch::kUInt8).to(torch::kFloat32)/255;
            auto out=model->forward(x);
            auto pc=out.first.argmax(1),pi=out.second.argmax(1);
            for(size_t j=i;j<end;++j){
                const auto& g=labels[val[j]];
                bool c=codes.at(pc[j-i].item<int64_t>())==rs::normalize_codepoint(g.codepoint);
                bool t=pi[j-i].item<int64_t>()==g.italic;
                correct+=c;italics+=t;both+=c&&t;
            }
        }
        std::cout<<"Validation glyphs="<<val.size()<<" preprocessing="<<(line?"line":"glyph")
                 <<" character="<<100.0*correct/val.size()<<"% italic="<<100.0*italics/val.size()
                 <<"% both="<<100.0*both/val.size()<<"%\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
