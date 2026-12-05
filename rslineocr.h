#pragma once
#include <tesseract/baseapi.h>
#include <tesseract/resultiterator.h>
#include <memory>
#include <string>
#include <vector>
#include <stdexcept>

namespace rs {
struct OcrSymbol {
    std::string text;
    int x=0,y=0,right=0,bottom=0;
    float confidence=0;
};
struct OcrWord {
    std::string text;
    int x=0,y=0,right=0,bottom=0;
};
struct LineOcrResult {
    std::string text;
    double confidence=-1;
    int psm=0;
    std::vector<OcrSymbol> symbols;
    std::vector<OcrWord> words;
};
class LineOcr {
    tesseract::TessBaseAPI api;
    LineOcrResult recognize(const unsigned char* pixels,int w,int h,int stride,
                            tesseract::PageSegMode mode) {
        api.Clear();
        api.ClearAdaptiveClassifier();
        api.SetPageSegMode(mode);
        api.SetImage(pixels,w,h,1,stride);
        if(api.Recognize(nullptr)!=0) throw std::runtime_error("OCR failed");
        LineOcrResult r;
        r.psm=int(mode);
        std::unique_ptr<char[]> text(api.GetUTF8Text());
        if(text) r.text=text.get();
        while(!r.text.empty() && (r.text.back()=='\n'||r.text.back()=='\r'))
            r.text.pop_back();
        std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
        if(it){
            double sum=0; unsigned n=0;
            do {
                std::unique_ptr<char[]> word(it->GetUTF8Text(tesseract::RIL_WORD));
                float c=it->Confidence(tesseract::RIL_WORD);
                if(word && word[0] && c>=0){sum+=c;++n;}
                OcrWord w;
                if(word && word[0] && it->BoundingBox(tesseract::RIL_WORD,&w.x,&w.y,&w.right,&w.bottom)){
                    w.text=word.get(); r.words.push_back(std::move(w));
                }
            }while(it->Next(tesseract::RIL_WORD));
            if(n) r.confidence=sum/n;
            it->Begin();
            do {
                std::unique_ptr<char[]> s(it->GetUTF8Text(tesseract::RIL_SYMBOL));
                OcrSymbol g;
                if(s && s[0] && it->BoundingBox(tesseract::RIL_SYMBOL,
                    &g.x,&g.y,&g.right,&g.bottom)){
                    g.text=s.get();
                    g.confidence=it->Confidence(tesseract::RIL_SYMBOL);
                    r.symbols.push_back(std::move(g));
                }
            }while(it->Next(tesseract::RIL_SYMBOL));
        }
        return r;
    }
public:
    explicit LineOcr(const std::string& data,const std::string& language="rasterscribe"){
        if(api.Init(data.c_str(),language.c_str(),tesseract::OEM_LSTM_ONLY)!=0)
            throw std::runtime_error("Cannot initialize line OCR model");
        api.SetVariable("tessedit_char_blacklist","|");
    }
    LineOcrResult operator()(const unsigned char* pixels,int w,int h,int stride){
        if(!pixels||w<=0||h<=0||stride<w) throw std::runtime_error("Invalid line raster");
        auto a=recognize(pixels,w,h,stride,tesseract::PSM_SINGLE_LINE);
        auto b=recognize(pixels,w,h,stride,tesseract::PSM_RAW_LINE);
        if(a.text.empty()!=b.text.empty()) return a.text.empty()?b:a;
        // Prefer PSM7 on ties; keep geometry from the chosen recognition.
        return b.confidence>a.confidence?b:a;
    }
};
}
