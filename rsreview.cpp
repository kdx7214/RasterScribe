#include <QtWidgets>
#include "rsglyph.h"

int main(int argc,char** argv){
    QApplication app(argc,argv);
    QWidget window;
    window.setWindowTitle("RasterScribe — Review");
    auto* layout=new QVBoxLayout(&window);
    auto* open=new QPushButton("Open subtitle image...");
    auto* image=new QLabel;
    image->setAlignment(Qt::AlignCenter);
    auto* scroll=new QScrollArea;
    scroll->setWidget(image);
    scroll->setWidgetResizable(true);
    auto* zoom=new QSpinBox;
    zoom->setRange(25,800);zoom->setValue(200);zoom->setSuffix("%");
    auto* controls=new QHBoxLayout;
    controls->addWidget(open);controls->addWidget(new QLabel("Zoom:"));controls->addWidget(zoom);
    controls->addStretch();
    layout->addLayout(controls);layout->addWidget(scroll,2);
    auto* tabs=new QTabWidget;
    auto* visual=new QTextEdit;
    auto* markup=new QPlainTextEdit;
    visual->setAcceptRichText(false);
    tabs->addTab(visual,"Visual");tabs->addTab(markup,"HTML italic tags");
    auto* italic=new QPushButton("Italic (Ctrl+I)");
    layout->addWidget(italic);layout->addWidget(tabs,1);
    auto* status=new QLabel("Prototype — edits are not saved yet.");
    layout->addWidget(status);
    QImage original;
    auto refresh=[&](){
        if(!original.isNull())image->setPixmap(QPixmap::fromImage(original.scaled(
            original.size()* (zoom->value()/100.0),Qt::KeepAspectRatio,Qt::FastTransformation)));
    };
    image->setStyleSheet("background-color: #404040;");
    QObject::connect(zoom,qOverload<int>(&QSpinBox::valueChanged),&window,[&](int){refresh();});
    auto load=[&](const QString& path){
        try{
            auto im=rs::read_pam(path.toStdString());
            original=QImage(im.rgba.data(),im.w,im.h,im.w*4,QImage::Format_RGBA8888).copy();
            refresh();window.setWindowTitle("RasterScribe — "+QFileInfo(path).fileName());
        }catch(const std::exception& e){QMessageBox::warning(&window,"Cannot open image",e.what());}
    };
    QObject::connect(open,&QPushButton::clicked,&window,[&](){
        auto path=QFileDialog::getOpenFileName(&window,"Open subtitle image",QString(),"Subtitle images (*.pam)");
        if(!path.isEmpty())load(path);
    });
    auto toggle=[&](){
        if(tabs->currentIndex()!=0)return;
        QTextCharFormat fmt;fmt.setFontItalic(!visual->fontItalic());
        visual->mergeCurrentCharFormat(fmt);visual->setFocus();
    };
    QObject::connect(italic,&QPushButton::clicked,&window,toggle);
    auto* shortcut=new QShortcut(QKeySequence("Ctrl+I"),&window);
    QObject::connect(shortcut,&QShortcut::activated,&window,toggle);
    bool switching=false;
    QObject::connect(tabs,&QTabWidget::currentChanged,&window,[&](int index){
        if(switching)return;
        if(index==1){
            QString result;bool active=false;
            QTextCursor c(visual->document());
            for(int i=0;i<visual->document()->characterCount()-1;++i){
                c.setPosition(i);c.movePosition(QTextCursor::NextCharacter,QTextCursor::KeepAnchor);
                bool it=c.charFormat().fontItalic();
                if(it!=active){result+=it?"<i>":"</i>";active=it;}
                QString t=c.selectedText();t.replace(QChar(0x2029),'\n');result+=t;
                i=c.position()-1;
            }
            if(active)result+="</i>";
            markup->setPlainText(result);
        }else{
            QString raw=markup->toPlainText();
            bool active=false,valid=true;
            for(qsizetype i=0;i<raw.size();){
                if(raw.mid(i,3)=="<i>"){if(active){valid=false;break;}active=true;i+=3;}
                else if(raw.mid(i,4)=="</i>"){if(!active){valid=false;break;}active=false;i+=4;}
                else ++i;
            }
            if(active||!valid){
                switching=true;tabs->setCurrentIndex(1);switching=false;
                QMessageBox::warning(&window,"Italic tags","Please balance the italic tags before switching modes.");return;
            }
            visual->clear();QTextCursor c(visual->document());QTextCharFormat fmt;
            for(qsizetype i=0;i<raw.size();){
                if(raw.mid(i,3)=="<i>"){fmt.setFontItalic(true);i+=3;}
                else if(raw.mid(i,4)=="</i>"){fmt.setFontItalic(false);i+=4;}
                else {auto end=raw.indexOf('<',i+1);if(end<0)end=raw.size();c.insertText(raw.mid(i,end-i),fmt);i=end;}
            }
        }
        italic->setEnabled(index==0);
    });
    if(argc>1)load(QString::fromLocal8Bit(argv[1]));
    window.resize(900,650);window.show();
    return app.exec();
}
