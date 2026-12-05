#pragma once
#include "../rsbitmapocr.h"
#include "wordnet.h"

namespace rs {
struct FormattedLine {
    std::string text;
    bool aligned=true;
};
class BitmapFormatter {
    Net net;
public:
    explicit BitmapFormatter(const std::string& model){
        torch::load(net,model);
        net->eval();
    }
    FormattedLine operator()(const Image& im,const LineOcrResult& line){
        torch::NoGradGuard guard;
        std::vector<bool> mask(line.text.size(),false);
        size_t cursor=0;
        bool previous=false;
        auto whitespace=[](const std::string& s,size_t a,size_t b){
            for(;a<b;++a)if(s[a]!=' '&&s[a]!='\t')return false;
            return true;
        };
        for(const auto& word:line.words){
            auto pos=line.text.find(word.text,cursor);
            if(pos==std::string::npos || !whitespace(line.text,cursor,pos)
                || word.x<0 || word.y<0 || word.right>im.w || word.bottom>im.h
                || word.right<=word.x || word.bottom<=word.y)
                return {line.text,false};
            Image crop{word.right-word.x,word.bottom-word.y,{}};
            for(int y=word.y;y<word.bottom;++y){
                auto p=im.rgba.begin()+(size_t(y)*im.w+word.x)*4;
                crop.rgba.insert(crop.rgba.end(),p,p+crop.w*4);
            }
            bool italic=net->forward(pixels(crop).unsqueeze(0))
                .softmax(1)[0][1].item<double>()>=0.5;
            size_t end=pos+word.text.size();
            if(italic)std::fill(mask.begin()+(previous?cursor:pos),mask.begin()+end,true);
            cursor=end;
            previous=italic;
        }
        if(!whitespace(line.text,cursor,line.text.size()))return {line.text,false};
        std::string out;
        bool active=false;
        for(size_t i=0;i<line.text.size();++i){
            if(mask[i]!=active){active=mask[i];out+=active?"<i>":"</i>";}
            out+=line.text[i];
        }
        if(active)out+="</i>";
        return {out,true};
    }
};
}
