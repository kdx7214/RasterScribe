#include <QtWidgets>
#include "rsglyph.h"

int main(int argc,char** argv){
    QApplication app(argc,argv);
    struct ReviewWindow:QWidget{std::function<bool()> canClose;void closeEvent(QCloseEvent* e) override{if(!canClose||canClose())e->accept();else e->ignore();}} window;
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
    layout->addLayout(controls);
    auto* split=new QSplitter;
    auto* list=new QListWidget;
    auto* editor=new QWidget;
    auto* panel=new QVBoxLayout(editor);
    split->addWidget(list);split->addWidget(editor);split->setStretchFactor(1,1);
    layout->addWidget(split,1);panel->addWidget(scroll,2);
    auto* tabs=new QTabWidget;
    auto* visual=new QTextEdit;
    auto* markup=new QPlainTextEdit;
    visual->setAcceptRichText(false);
    tabs->addTab(visual,"Visual");tabs->addTab(markup,"HTML italic tags");
    auto* italic=new QPushButton("Italic (Ctrl+I)");
    panel->addWidget(italic);panel->addWidget(tabs,1);
    auto* save=new QPushButton("Save (Ctrl+S)");
    auto* skip=new QPushButton("Skip");
    auto* actions=new QHBoxLayout;actions->addWidget(skip);actions->addWidget(save);panel->addLayout(actions);
    save->setEnabled(false);skip->setEnabled(false);
    auto* status=new QLabel("Open a review list to begin.");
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
            refresh();window.setWindowTitle("RasterScribe — "+QFileInfo(path).fileName());return true;
        }catch(const std::exception& e){QMessageBox::warning(&window,"Cannot open image",e.what());return false;}
    };
    auto toggle=[&](){
        if(tabs->currentIndex()!=0)return;
        QTextCharFormat fmt;fmt.setFontItalic(!visual->fontItalic());
        visual->mergeCurrentCharFormat(fmt);visual->setFocus();
    };
    QObject::connect(italic,&QPushButton::clicked,&window,toggle);
    auto* shortcut=new QShortcut(QKeySequence("Ctrl+I"),&window);
    QObject::connect(shortcut,&QShortcut::activated,&window,toggle);
    bool switching=false;
    auto serialize=[&](){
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
            return result;
    };
    auto parse=[&](const QString& raw){
            bool active=false,valid=true;
            for(qsizetype i=0;i<raw.size();){
                if(raw.mid(i,3)=="<i>"){if(active){valid=false;break;}active=true;i+=3;}
                else if(raw.mid(i,4)=="</i>"){if(!active){valid=false;break;}active=false;i+=4;}
                else ++i;
            }
            if(active||!valid){
                QMessageBox::warning(&window,"Italic tags","Please balance the italic tags before switching modes.");return false;
            }
            visual->clear();QTextCursor c(visual->document());QTextCharFormat fmt;
            for(qsizetype i=0;i<raw.size();){
                if(raw.mid(i,3)=="<i>"){fmt.setFontItalic(true);i+=3;}
                else if(raw.mid(i,4)=="</i>"){fmt.setFontItalic(false);i+=4;}
                else {auto end=raw.indexOf('<',i+1);if(end<0)end=raw.size();c.insertText(raw.mid(i,end-i),fmt);i=end;}
            }
        return true;
    };
    QObject::connect(tabs,&QTabWidget::currentChanged,&window,[&](int index){
        if(switching)return;
        if(index==1)markup->setPlainText(serialize());
        else if(!parse(markup->toPlainText())){
            switching=true;tabs->setCurrentIndex(1);switching=false;return;
        }
        italic->setEnabled(index==0);
    });
    struct Entry{QString id,path;};
    QVector<Entry> entries;
    QDir queue;
    int current=-1;
    QString loaded;
    auto contents=[&](){return tabs->currentIndex()==0?serialize():markup->toPlainText();};
    auto read=[](const QString& path,QString& result){
        QFile f(path);if(!f.open(QIODevice::ReadOnly))return false;
        result=QString::fromUtf8(f.readAll());return f.error()==QFile::NoError;
    };
    auto verified=[&](int i){return queue.exists(entries[i].id+".verified.txt");};
    auto progress=[&](){
        int count=0;
        for(int i=0;i<entries.size();++i){
            bool done=verified(i);count+=done;
            list->item(i)->setText((done?QString("✓ "):QString("○ "))+QFileInfo(entries[i].path).fileName());
        }
        status->setText(QString("%1 of %2 verified").arg(count).arg(entries.size()));
    };
    auto discard=[&](){
        return current<0||contents()==loaded||QMessageBox::question(&window,"Unsaved edits","Discard unsaved edits?")==QMessageBox::Yes;
    };
    auto select=[&](int i){
        if(i<0||i>=entries.size())return false;
        QString raw;
        if(!read(queue.filePath(entries[i].id+(verified(i)?".verified.txt":".ocr.txt")),raw)||!load(entries[i].path)){
            QMessageBox::warning(&window,"Review","Cannot load review entry.");return false;
        }
        if(!verified(i)&&raw.endsWith('\n'))raw.chop(1);
        switching=true;markup->setPlainText(raw);
        if(tabs->currentIndex()==0&&!parse(raw))tabs->setCurrentIndex(1);
        italic->setEnabled(tabs->currentIndex()==0);switching=false;
        current=i;loaded=contents();
        QSignalBlocker block(list);list->setCurrentRow(i);
        save->setEnabled(true);skip->setEnabled(true);return true;
    };
    auto openQueue=[&](const QString& dir){
        QDir candidate(dir);QString raw;
        if(!candidate.exists(".complete")||!read(candidate.filePath("queue.tsv"),raw)){
            QMessageBox::warning(&window,"Review","Not a complete review queue.");return;
        }
        QVector<Entry> next;QSet<QString> ids;
        for(const auto& line:raw.split('\n',Qt::SkipEmptyParts)){
            auto fields=line.split('\t');
            if(fields.size()!=2||!QRegularExpression("^[0-9]+$").match(fields[0]).hasMatch()||ids.contains(fields[0])){
                QMessageBox::warning(&window,"Review","Invalid review list.");return;
            }
            ids.insert(fields[0]);next.push_back({fields[0],fields[1]});
        }
        if(next.isEmpty()||!discard())return;
        queue=candidate;entries=next;current=-1;
        {QSignalBlocker block(list);list->clear();for(const auto& e:entries)list->addItem(e.id);}
        save->setEnabled(false);skip->setEnabled(false);progress();
        int i=0;while(i<entries.size()&&verified(i))++i;
        select(i==entries.size()?0:i);
    };
    open->setText("Open review list...");
    QObject::connect(open,&QPushButton::clicked,&window,[&](){
        auto dir=QFileDialog::getExistingDirectory(&window,"Open review queue");
        if(!dir.isEmpty())openQueue(dir);
    });
    QObject::connect(list,&QListWidget::currentRowChanged,&window,[&](int i){
        if(i==current)return;
        if(!discard()||!select(i)){QSignalBlocker block(list);list->setCurrentRow(current);}
    });
    auto advance=[&](){
        for(int i=current+1;i<entries.size();++i)if(!verified(i)){select(i);return;}
        for(int i=0;i<current;++i)if(!verified(i)){select(i);return;}
        if(current>=0&&verified(current))window.close();
        else status->setText(status->text()+" — Unfinished entry remains");
    };
    auto saveCurrent=[&](){
        if(current<0)return;
        QString raw=contents();bool active=false;
        for(qsizetype i=0;i<raw.size();++i){
            if(raw.mid(i,3)=="<i>"){if(active){QMessageBox::warning(&window,"Review","Nested italic tags.");return;}active=true;i+=2;}
            else if(raw.mid(i,4)=="</i>"){if(!active){QMessageBox::warning(&window,"Review","Unbalanced italic tags.");return;}active=false;i+=3;}
        }
        if(active){QMessageBox::warning(&window,"Review","Unbalanced italic tags.");return;}
        QSaveFile f(queue.filePath(entries[current].id+".verified.txt"));
        auto bytes=raw.toUtf8();
        if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit()){
            QMessageBox::warning(&window,"Review","Could not save correction.");return;
        }
        loaded=raw;progress();advance();
    };
    QObject::connect(save,&QPushButton::clicked,&window,saveCurrent);
    auto* saveKey=new QShortcut(QKeySequence::Save,&window);
    QObject::connect(saveKey,&QShortcut::activated,&window,saveCurrent);
    QObject::connect(skip,&QPushButton::clicked,&window,[&](){if(discard())advance();});
    if(argc>1){
        QString path=QString::fromLocal8Bit(argv[1]);
        if(QFileInfo(path).isDir())openQueue(path);else load(path);
    }
    window.canClose=discard;
    window.resize(1050,650);window.show();
    return app.exec();
}
