#include "../rsglyph.h"
#include <tesseract/baseapi.h>
#include <iostream>
#include <memory>
int main(int argc,char** argv){
    if(argc<2){std::cerr<<"Usage: rstesseract image.pam ...\n";return 1;}
    try{
        tesseract::TessBaseAPI api;
        const char* vars[]={"load_system_dawg","load_freq_dawg"};
        const char* vals[]={"0","0"};
        std::vector<std::string> names(vars,vars+2),values(vals,vals+2);
        if(api.Init(nullptr,"eng",tesseract::OEM_LSTM_ONLY,nullptr,0,&names,&values,false))
            throw std::runtime_error("Tesseract initialization failed");
        api.SetPageSegMode(tesseract::PSM_SINGLE_BLOCK);
        for(int i=1;i<argc;++i){
            auto im=rs::read_pam(argv[i]);
            int scale=im.h<60?3:1,pad=12,w=im.w*scale+2*pad,h=im.h*scale+2*pad;
            std::vector<unsigned char> pixels(size_t(w)*h,255);
            for(int y=0;y<im.h*scale;++y)for(int x=0;x<im.w*scale;++x){
                auto p=&im.rgba[(size_t(y/scale)*im.w+x/scale)*4];
                if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)
                    pixels[size_t(y+pad)*w+x+pad]=0;
            }
            api.SetImage(pixels.data(),w,h,1,w);
            api.SetSourceResolution(300);
            if(api.Recognize(nullptr))throw std::runtime_error("Recognition failed");
            std::unique_ptr<char[]> txt(api.GetUTF8Text());
            std::cout<<"IMAGE\t"<<argv[i]<<"\nTEXT\n"<<(txt?txt.get():"")<<"BOXES (scaled coordinates; scale="<<scale<<", pad="<<pad<<")\n";
            for(auto level:{tesseract::RIL_TEXTLINE,tesseract::RIL_WORD,tesseract::RIL_SYMBOL}){
                std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
                if(!it)continue;
                do{
                    int l,t,r,b;
                    if(!it->BoundingBox(level,&l,&t,&r,&b))continue;
                    std::unique_ptr<char[]> label(it->GetUTF8Text(level));
                    std::cout<<int(level)<<'\t'<<l<<'\t'<<t<<'\t'<<r<<'\t'<<b<<'\t'<<(label?label.get():"")<<'\n';
                }while(it->Next(level));
            }
            std::cout<<"FONT ATTRIBUTES\n";
            std::unique_ptr<tesseract::ResultIterator> words(api.GetIterator());
            if(words)do{
                bool bold=false,italic=false,underlined=false,monospace=false,serif=false,smallcaps=false;
                int size=0,id=-1;
                const char* font=words->WordFontAttributes(&bold,&italic,&underlined,&monospace,&serif,&smallcaps,&size,&id);
                std::unique_ptr<char[]> word(words->GetUTF8Text(tesseract::RIL_WORD));
                std::cout<<"FONT\t"<<(word?word.get():"")<<"\titalic="<<italic<<"\tfont="<<(font?font:"(none)")<<"\tid="<<id<<'\n';
            }while(words->Next(tesseract::RIL_WORD));
            words.reset();
            api.Clear();
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
