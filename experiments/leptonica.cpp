#include "../rsglyph.h"
#include <leptonica/allheaders.h>
#include <iostream>
int main(int argc,char** argv){
    if(argc<2){std::cerr<<"Usage: rsleptonica image.pam ...\n";return 1;}
    try{
        for(int i=1;i<argc;++i){
            auto im=rs::read_pam(argv[i]);
            PIX* pix=pixCreate(im.w,im.h,1);
            if(!pix)throw std::runtime_error("Cannot allocate image");
            for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
                auto p=&im.rgba[(size_t(y)*im.w+x)*4];
                if(p[3]&&(77u*p[0]+150u*p[1]+29u*p[2])/256>=64)
                    pixSetPixel(pix,x,y,1);
            }
            std::cout<<"IMAGE\t"<<argv[i]<<'\n';
            for(int close:{0,1,2,3}){
                PIX* work=close?pixCloseBrick(nullptr,pix,1,2*close+1):pixClone(pix);
                if(!work){pixDestroy(&pix);throw std::runtime_error("Morphology failed");}
                BOXA* boxes=pixConnComp(work,nullptr,8);
                if(!boxes){pixDestroy(&work);pixDestroy(&pix);throw std::runtime_error("Component extraction failed");}
                std::cout<<"Vertical closing radius="<<close<<" components="<<boxaGetCount(boxes)<<'\n';
                for(int j=0;j<boxaGetCount(boxes);++j){
                    int x,y,w,h;
                    boxaGetBoxGeometry(boxes,j,&x,&y,&w,&h);
                    std::cout<<x<<'\t'<<y<<'\t'<<w<<'\t'<<h<<'\n';
                }
                boxaDestroy(&boxes);pixDestroy(&work);
            }
            PIXA* parts=nullptr;
            BOXA* raw=pixConnComp(pix,&parts,8);
            if(!raw||!parts)throw std::runtime_error("Cannot extract components");
            for(int j=0;j<boxaGetCount(raw);++j){
                int x,y,w,h;
                boxaGetBoxGeometry(raw,j,&x,&y,&w,&h);
                if(w<8||h<8||w*4<h*3)continue;
                PIX* part=pixaGetPix(parts,j,L_CLONE);
                std::cout<<"Component "<<x<<','<<y<<" "<<w<<"x"<<h<<'\n';
                for(int delta:{1,2,4}){
                    BOXA* split=pixSplitComponentWithProfile(part,delta,delta,nullptr);
                    std::cout<<"  delta="<<delta<<" pieces="<<(split?boxaGetCount(split):0);
                    if(split)for(int k=0;k<boxaGetCount(split);++k){
                        int a,b,c,d;
                        boxaGetBoxGeometry(split,k,&a,&b,&c,&d);
                        std::cout<<" ["<<x+a<<','<<y+b<<','<<c<<','<<d<<']';
                    }
                    std::cout<<'\n';
                    boxaDestroy(&split);
                }
                pixDestroy(&part);
            }
            boxaDestroy(&raw);pixaDestroy(&parts);
            pixDestroy(&pix);
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
