#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <ctime>
#include <stdexcept>
#include <cctype>
#include <limits>
using namespace std;

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

static string nowTimestamp() {//abi wali date ot time ko return krta
    time_t t = time(NULL);
    tm *lt = localtime(&t);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y%m%d_%H%M%S", lt);
    return buf;
}

static string trim(const string &s){//string k age or peeche se space remove krta
    size_t a=0,b=s.size();
    while(a<b && isspace((unsigned char)s[a])) a++;
    while(b>a && isspace((unsigned char)s[b-1])) b--;
    return s.substr(a,b-a);
}

static vector<string> split(const string &s, char d='|'){//'|' se string ko alg krta
    vector<string> out; string cur;
    for(size_t i=0;i<s.size();i++){
        char c=s[i];
        if(c==d){ out.push_back(cur); cur.clear(); }
        else cur+=c;
    }
    out.push_back(cur); return out;
}

static void flushLine(){//ghlt cin pe buffer ko clear krta
    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
}

static string stripQuotes(const string& s){//string k age or peeche se quotes remove krta
    if(s.size()>=2 && ((s.front()=='"' && s.back()=='"') || (s.front()=='\'' && s.back()=='\'')))
        return s.substr(1, s.size()-2);
    return s;
}

struct Saveable {
    virtual void save(const string& path)=0;
    virtual int getWidth() const =0;
    virtual int getHeight() const =0;
    virtual ~Saveable(){}
};
struct Displayable {
    virtual void displayASCII() const=0;
    virtual void printInfo() const=0;
    virtual ~Displayable(){}
};
struct Loggable {
    virtual void logAction(const string& msg)=0;
    virtual string getTimestamp() const=0;
    virtual ~Loggable(){}
};

class Pixel {//setters or getters
    int r,g,b;
public:
    Pixel():r(0),g(0),b(0) {}
    Pixel(int r_,int g_,int b_):r(r_),g(g_),b(b_) {}
    int getR() const {return r;}
    int getG() const {return g;}
    int getB() const {return b;}
    void setR(int v){ r = clamp(v,0,255); }
    void setG(int v){ g = clamp(v,0,255); }
    void setB(int v){ b = clamp(v,0,255); }
    static int clamp(int v,int lo,int hi){ return max(lo,min(hi,v)); }//v ko lo or high k dermian me rkhta
    char toASCIIChar() const {//pixel ki brightness k hisab se ascii char choose krta
        int br = (r+g+b)/3;
        const string table = " .:-=+*#@";
        int idx = br * (int(table.size())-1) / 255;
        return table[idx];
    }
    Pixel operator+(const Pixel& p) const {//operator overloading karke do pixels ke rgb ko add krta hai
        return Pixel(clamp(r+p.r,0,255), clamp(g+p.g,0,255), clamp(b+p.b,0,255));
    }
    friend ostream& operator<<(ostream& os, const Pixel& p){//operator overload krta h take cout<<pixel kare to pixel ka ascii char print ho
        os<<p.toASCIIChar(); return os;
    }
};

class Image : public Saveable, public Displayable {
    Pixel **pixels;
    int width, height;

    void alloc(){
        pixels = new Pixel*[height];
        for(int i=0;i<height;i++) pixels[i] = new Pixel[width];
    }
    void dealloc(){
        if(!pixels) return;
        for(int i=0;i<height;i++) delete [] pixels[i];
        delete [] pixels;
        pixels=NULL;
    }
public:
    Image(int w=0,int h=0):pixels(NULL),width(w),height(h){ if(w>0&&h>0) alloc(); }
    Image(const Image& other):pixels(NULL),width(other.width),height(other.height){// nai image copy krta
        alloc();
        for(int r=0;r<height;r++) for(int c=0;c<width;c++) pixels[r][c]=other.pixels[r][c];
    }
    ~Image(){ dealloc(); }

    Pixel& at(int row,int col){ return pixels[row][col]; }
    const Pixel& at(int row,int col) const { return pixels[row][col]; }
    int getWidth() const { return width; }
    int getHeight() const { return height; }

    void save(const string& path){//image ko png me save krta
        vector<unsigned char> data(width*height*3);
        for(int y=0;y<height;y++){
            for(int x=0;x<width;x++){
                Pixel p = pixels[y][x];
                int idx = 3*(y*width+x);
                data[idx+0]=p.getR();
                data[idx+1]=p.getG();
                data[idx+2]=p.getB();
            }
        }
        if(!stbi_write_png(path.c_str(), width, height, 3, &data[0], width*3))
            throw runtime_error("Failed to write PNG");
    }

    void displayASCII() const {//image ko ascii char me display krta
        int stepY = max(1,height/20);
        int stepX = max(1,width/60);
        cout<<"=== ASCII Preview ("<<width<<" x "<<height<<") ===\n";
        for(int y=0;y<height;y+=stepY){
            for(int x=0;x<width;x+=stepX){
                cout<<at(y,x);
            }
            cout<<"\n";
        }
        cout<<"Image size: "<<width<<" x "<<height<<" | Total pixels: "<<width*height<<"\n";
    }
    void printInfo() const { cout<<"Image "<<width<<"x"<<height<<"\n"; }

    friend class FilterSession;
};

class Filter {
protected:
    int filterID;
    string filterName;
    string category;
    bool isEnabled;
public:
    Filter(int id,string n,string c):filterID(id),filterName(n),category(c),isEnabled(true){}
    virtual void apply(Image& img)=0;
    int getID() const {return filterID;}
    string getName() const {return filterName;}
    bool isActive() const {return isEnabled;}
    void setEnabled(bool b){isEnabled=b;}
    string getCategory() const {return category;}
    virtual string describe() const { return filterName; }
    virtual Filter* clone() const =0;
    virtual ~Filter(){}
};

class GrayscaleFilter: public Filter{
public:
    GrayscaleFilter():Filter(1,"Grayscale","Pixel Transform"){}
    void apply(Image& img){//her pixel me rgb ki avg le ke grayscale krta
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p = img.at(r,c);
                int v=(p.getR()+p.getG()+p.getB())/3;
                p.setR(v); p.setG(v); p.setB(v);
            }
    }
    string describe() const { return "Grayscale"; }
    Filter* clone() const { return new GrayscaleFilter(*this); }
};

class InvertFilter: public Filter{
public:
    InvertFilter():Filter(2,"Invert","Pixel Transform"){}
    void apply(Image& img){
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p = img.at(r,c);
                p.setR(255-p.getR());
                p.setG(255-p.getG());
                p.setB(255-p.getB());
            }
    }
    string describe() const { return "Invert"; }
    Filter* clone() const { return new InvertFilter(*this); }
};

class BrightnessFilter: public Filter{
    int amount;
public:
    BrightnessFilter(int amt=0):Filter(3,"Brightness Adjust","Pixel Transform"),amount(amt){}
    void apply(Image& img){//user ke de hui amount add krta h rgb me
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p = img.at(r,c);
                p.setR(p.getR()+amount);
                p.setG(p.getG()+amount);
                p.setB(p.getB()+amount);
            }
    }
    string describe() const { return "BrightnessAdjust(" + to_string(amount) + ")"; }
    Filter* clone() const { return new BrightnessFilter(*this); }
};

class ContrastFilter: public Filter{
public:
    ContrastFilter():Filter(4,"Contrast Stretch","Pixel Transform"){}
    void apply(Image& img){//rgb ka max or min pixel nikal k new rgb her pixel ki bnata h formual k hiab se
        int minR=255,minG=255,minB=255,maxR=0,maxG=0,maxB=0;
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p=img.at(r,c);
                minR=min(minR,p.getR()); maxR=max(maxR,p.getR());
                minG=min(minG,p.getG()); maxG=max(maxG,p.getG());
                minB=min(minB,p.getB()); maxB=max(maxB,p.getB());
            }
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p=img.at(r,c);
                int nr = (maxR==minR)?p.getR():(p.getR()-minR)*255/(maxR-minR);
                int ng = (maxG==minG)?p.getG():(p.getG()-minG)*255/(maxG-minG);
                int nb = (maxB==minB)?p.getB():(p.getB()-minB)*255/(maxB-minB);
                p.setR(nr); p.setG(ng); p.setB(nb);
            }
    }
    string describe() const { return "ContrastStretch"; }
    Filter* clone() const { return new ContrastFilter(*this); }
};

class RedChannelFilter: public Filter{
public:
    RedChannelFilter():Filter(5,"Red Channel Only","Pixel Transform"){}
    void apply(Image& img){//grean or blue ko 0 krta
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p=img.at(r,c);
                p.setG(0); p.setB(0);
            }
    }
    string describe() const { return "RedChannel"; }
    Filter* clone() const { return new RedChannelFilter(*this); }
};

class GreenChannelFilter: public Filter{
public:
    GreenChannelFilter():Filter(6,"Green Channel Only","Pixel Transform"){}
    void apply(Image& img){//red ki tra
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p=img.at(r,c);
                p.setR(0); p.setB(0);
            }
    }
    string describe() const { return "GreenChannel"; }
    Filter* clone() const { return new GreenChannelFilter(*this); }
};

class BlueChannelFilter: public Filter{
public:
    BlueChannelFilter():Filter(7,"Blue Channel Only","Pixel Transform"){}
    void apply(Image& img){//red ki tra
        for(int r=0;r<img.getHeight();r++)
            for(int c=0;c<img.getWidth();c++){
                Pixel &p=img.at(r,c);
                p.setR(0); p.setG(0);
            }
    }
    string describe() const { return "BlueChannel"; }
    Filter* clone() const { return new BlueChannelFilter(*this); }
};

class BoxBlurFilter: public Filter{
public:
    BoxBlurFilter():Filter(8,"Box Blur (3x3)","Spatial Filter"){}
    void apply(Image& img){//her pixel ke as pas wale block ka avg le ke new pixel bnata h
        Image copy = img;
        for(int r=0;r<img.getHeight();r++){
            for(int c=0;c<img.getWidth();c++){
                int sumR=0,sumG=0,sumB=0,count=0;
                for(int dr=-1;dr<=1;dr++)
                    for(int dc=-1;dc<=1;dc++){
                        int nr=r+dr,nc=c+dc;
                        if(nr>=0&&nr<img.getHeight()&&nc>=0&&nc<img.getWidth()){
                            Pixel p=copy.at(nr,nc);
                            sumR+=p.getR(); sumG+=p.getG(); sumB+=p.getB(); count++;
                        }
                    }
                Pixel &p=img.at(r,c);
                p.setR(sumR/count);
                p.setG(sumG/count);
                p.setB(sumB/count);
            }
        }
    }
    string describe() const { return "BoxBlur"; }
    Filter* clone() const { return new BoxBlurFilter(*this); }
};

class FlipHorizontal: public Filter{
public:
    FlipHorizontal():Filter(9,"Flip Horizontal","Geometric"){}
    void apply(Image& img){//swap krta h left se right wale pixels ko
        int w=img.getWidth(), h=img.getHeight();
        for(int r=0;r<h;r++){
            for(int c=0;c<w/2;c++){
                swap(img.at(r,c), img.at(r,w-1-c));
            }
        }
    }
    string describe() const { return "FlipHorizontal"; }
    Filter* clone() const { return new FlipHorizontal(*this); }
};

class FlipVertical: public Filter{
public:
    FlipVertical():Filter(10,"Flip Vertical","Geometric"){}
    void apply(Image& img){//horizontal jesa lekin upr se neeche wale pixels ko swap krta
        int w=img.getWidth(), h=img.getHeight();
        for(int r=0;r<h/2;r++){
            for(int c=0;c<w;c++){
                swap(img.at(r,c), img.at(h-1-r,c));
            }
        }
    }
    string describe() const { return "FlipVertical"; }
    Filter* clone() const { return new FlipVertical(*this); }
};

class CatalogFileManager {
    string filePath;
public:
    CatalogFileManager():filePath("catalog.txt"){}
    vector<string> loadRaw(){//file open kr k her line ko store kr ke list k tor pe return krta
        vector<string> lines;
        ifstream in(filePath.c_str());
        string line;
        while(getline(in,line)) lines.push_back(line);
        return lines;
    }
    void saveRaw(const vector<string>& lines){//file ko overwrite kr k hr string ko line k tor pe save krta
        ofstream out(filePath.c_str());
        for(size_t i=0;i<lines.size();i++) out<<lines[i]<<"\n";
    }
};

class FilterCatalog {
    vector<Filter*> filters;
    CatalogFileManager fileMgr;
public:
    FilterCatalog(){ loadFromFile(); }
    ~FilterCatalog(){ for(size_t i=0;i<filters.size();i++) delete filters[i]; }

    void loadFromFile(){//file ready krta
        vector<string> raw = fileMgr.loadRaw();
        if(raw.empty()){//agar file empty h to default filters ko file me save krta
            raw.push_back("01|Grayscale|Pixel Transform|1");
            raw.push_back("02|Invert|Pixel Transform|1");
            raw.push_back("03|Brightness Adjust|Pixel Transform|1");
            raw.push_back("04|Contrast Stretch|Pixel Transform|1");
            raw.push_back("05|Red Channel Only|Pixel Transform|1");
            raw.push_back("06|Green Channel Only|Pixel Transform|1");
            raw.push_back("07|Blue Channel Only|Pixel Transform|1");
            raw.push_back("08|Box Blur (3x3)|Spatial Filter|1");
            raw.push_back("09|Flip Horizontal|Geometric|1");
            raw.push_back("10|Flip Vertical|Geometric|1");
            fileMgr.saveRaw(raw);
        }

        for(size_t i=0;i<filters.size();i++) delete filters[i];//purane filters ko delete krta h take memory leak na ho
        filters.clear();

        for(size_t i=0;i<raw.size();i++){
            vector<string> parts=split(trim(raw[i]),'|');//hr line ko '|' se split krta
            if(parts.size()<4) continue;
            int id=atoi(parts[0].c_str());
            int enabled=atoi(parts[3].c_str());
            Filter* f=NULL;
            switch(id){//id ke hisab se filter ka object bnata h
                case 1: f=new GrayscaleFilter();break;
                case 2: f=new InvertFilter();break;
                case 3: f=new BrightnessFilter(0);break;
                case 4: f=new ContrastFilter();break;
                case 5: f=new RedChannelFilter();break;
                case 6: f=new GreenChannelFilter();break;
                case 7: f=new BlueChannelFilter();break;
                case 8: f=new BoxBlurFilter();break;
                case 9: f=new FlipHorizontal();break;
                case 10:f=new FlipVertical();break;
            }
            if(f){ f->setEnabled(enabled==1); filters.push_back(f); }//filter ko enabled ya disabled krta
        }
    }

    void saveCatalog(){//her line ko dobara bna k use file me save krta 
        vector<string> raw;
        for(size_t i=0;i<filters.size();i++){
            Filter* f=filters[i];
            string line = (f->getID()<10 ? "0" : "") + to_string(f->getID())
                + "|" + f->getName() + "|" + f->getCategory()
                + "|" + (f->isActive()?"1":"0");
            raw.push_back(line);
        }
        fileMgr.saveRaw(raw);
    }

    Filter* getFilter(int id){//id k hisab se filter ka pointer return krta
        for(size_t i=0;i<filters.size();i++) if(filters[i]->getID()==id) return filters[i];
        return NULL;
    }
    void toggleFilter(int id){//enable/disable ko change kr deta
        Filter* f=getFilter(id);
        if(f){ f->setEnabled(!f->isActive()); saveCatalog(); }
    }
    void displayAll(){//sare filters ko print krta
        cout<<"Available Filters:\n";
        for(size_t i=0;i<filters.size();i++){
            Filter* f=filters[i];
            cout<<setw(2)<<setfill('0')<<f->getID()<<" "
                <<f->getName()<<" ["<<f->getCategory()<<"] "
                <<(f->isActive()?"Enabled":"Disabled")<<"\n";
        }
    }
};

struct CustomerRecord {
    string cnic, password, fullName, gender, phone, city;
    int isBlocked;
};

class CustomerFileManager {
    string filePath, blockedPath;
public:
    CustomerFileManager():filePath("customers.txt"),blockedPath("blocked_cnics.txt"){}
    vector<CustomerRecord> loadAll(){//file se sare customers ko read kr k list k tor pe return krta
        vector<CustomerRecord> v; ifstream in(filePath.c_str());
        string line;
        while(getline(in,line)){
            vector<string> p=split(trim(line),'|');
            if(p.size()<7) continue;
            CustomerRecord c;
            c.cnic=p[0]; c.password=p[1]; c.fullName=p[2];
            c.gender=p[3]; c.phone=p[4]; c.city=p[5]; c.isBlocked=atoi(p[6].c_str());
            v.push_back(c);
        }
        return v;
    }
    void saveAll(const vector<CustomerRecord>& list){//list me customers ko file me save krta
        ofstream out(filePath.c_str());
        for(size_t i=0;i<list.size();i++){
            const CustomerRecord &c=list[i];
            out<<c.cnic<<"|"<<c.password<<"|"<<c.fullName<<"|"<<c.gender<<"|"
               <<c.phone<<"|"<<c.city<<"|"<<c.isBlocked<<"\n";
        }
    }
    bool isCNICBlocked(const string& cnic){//blocked_cnics.txt file me check krta h ki cnic blocked h ya nahi
        ifstream in(blockedPath.c_str());
        string line;
        while(getline(in,line)) if(trim(line)==cnic) return true;
        return false;
    }
};

class SessionFileManager {
    string filePath;
public:
    SessionFileManager():filePath("sessions.txt"){}
    void appendSession(const string& rec){//nai session k record add krta h akhir m
        ofstream out(filePath.c_str(), ios::app);
        out<<rec<<"\n";
    }
    vector<string> loadByCNIC(const string& cnic){//file se same cnic wale session ko return krta
        vector<string> v; ifstream in(filePath.c_str());
        string line;
        while(getline(in,line)){
            if(line.find(cnic+"|")==0) v.push_back(line);
        }
        return v;
    }
    vector<string> loadAll(){//file se sari lines retrun krta
        vector<string> v; ifstream in(filePath.c_str());
        string line; while(getline(in,line)) v.push_back(line);
        return v;
    }
};

class ImageFileManager {
public:
    Image* loadImage(const string& path){//path se image ko load krta h aur Image object return krta
        int w,h,ch;
        unsigned char* data = stbi_load(path.c_str(), &w,&h,&ch,3);
        if(!data) return NULL;
        Image* img = new Image(w,h);
        for(int y=0;y<h;y++){
            for(int x=0;x<w;x++){
                int idx = 3*(y*w+x);
                img->at(y,x)=Pixel(data[idx],data[idx+1],data[idx+2]);
            }
        }
        stbi_image_free(data);
        return img;
    }
};

class User {
protected:
    string cnic,password,fullName;
public:
    virtual void showMenu()=0;
    string getCNIC() const {return cnic;}
    string getFullName() const {return fullName;}
    static bool validatePassword(const string& p){
        if(p.size()!=9) return false;
        bool hasUpper=false, hasDigit=false;
        for(size_t i=0;i<p.size();i++){ if(isupper(p[i])) hasUpper=true; if(isdigit(p[i])) hasDigit=true; }
        return hasUpper && hasDigit;
    }
    virtual ~User(){}
};

class Customer : public User, public Displayable, public Loggable {
    bool isBlocked;
    int sessionCount;
public:
    Customer(const CustomerRecord& r){
        cnic=r.cnic; password=r.password; fullName=r.fullName;
        isBlocked=(r.isBlocked==1);
        sessionCount=0;
    }
    bool isUserBlocked() const { return isBlocked; }
    void setSessionCount(int v){ sessionCount=v; }
    int getSessionCount() const { return sessionCount; }

    void showMenu(){}
    void displayASCII() const {}
    void printInfo() const { cout<<fullName<<" ("<<cnic<<")\n"; }
    void logAction(const string& msg){ cout<<"[CUSTOMER] "<<msg<<"\n"; }
    string getTimestamp() const { return nowTimestamp(); }
};

class Admin : public User, public Loggable {
public:
    Admin(){ cnic="3120288077135"; password="muhammad2007"; fullName="MuhammadAayanUmair"; }
    void showMenu(){}

    void manageFilterCatalog(FilterCatalog& cat){//filter ki id leke wo filter enable ya disable krta
        int ch;
        do{
            cout<<"\n=== Manage Filter Catalog ===\n";
            cat.displayAll();
            cout<<"Enter filter ID to toggle (0 to back): ";
            cin>>ch;
            if(ch!=0) cat.toggleFilter(ch);
        }while(ch!=0);
    }

    void blockCustomer(const string& cnic, CustomerFileManager& cfm){//cnic se customer ko block krta
        vector<CustomerRecord> list=cfm.loadAll();
        for(size_t i=0;i<list.size();i++) if(list[i].cnic==cnic) list[i].isBlocked=1;
        cfm.saveAll(list);
        ofstream out("blocked_cnics.txt", ios::app); out<<cnic<<"\n";
    }

    void deleteCustomer(const string& cnic, CustomerFileManager& cfm){//cnic se customer ko delete krta
        vector<CustomerRecord> list=cfm.loadAll(), outv;
        for(size_t i=0;i<list.size();i++) if(list[i].cnic!=cnic) outv.push_back(list[i]);
        cfm.saveAll(outv);
    }

    void manageCustomers(CustomerFileManager& cfm){//customer ko view, block, ya delete krne k liyai
        int ch;
        do{
            cout<<"\n=== Manage Customers ===\n1. View All\n2. Block by CNIC\n3. Delete by CNIC\n0. Back\nChoice: ";
            cin>>ch;
            if(ch==1){
                vector<CustomerRecord> list=cfm.loadAll();
                cout<<"CNIC | Name | Blocked\n";
                for(size_t i=0;i<list.size();i++)
                    cout<<list[i].cnic<<" | "<<list[i].fullName<<" | "<<list[i].isBlocked<<"\n";
            } else if(ch==2){
                string c; cout<<"CNIC: "; cin>>c;
                blockCustomer(c, cfm);
            } else if(ch==3){
                string c; cout<<"CNIC: "; cin>>c;
                deleteCustomer(c, cfm);
            }
        }while(ch!=0);
    }

    void viewAllSessions(SessionFileManager& sfm){//sessions.txt file se sare sessions ko print krta
        vector<string> all=sfm.loadAll();
        for(size_t i=0;i<all.size();i++) cout<<all[i]<<"\n";
    }
    void logAction(const string& msg){ cout<<"[ADMIN] "<<msg<<"\n"; }
    string getTimestamp() const { return nowTimestamp(); }
};

class AuthManager {
    int failedAttempts;
    const int MAX_ATTEMPTS;
public:
    AuthManager():failedAttempts(0),MAX_ATTEMPTS(3){}
    Customer* loginCustomer(const string& cnic,const string& pass, CustomerFileManager& cfm){//customer ko cnic or password check kr k login krta h or block state b check krta h. failed attempts b check krta h(max 3)
        vector<CustomerRecord> list=cfm.loadAll();
        for(size_t i=0;i<list.size();i++){
            if(list[i].cnic==cnic){
                if(list[i].isBlocked) return NULL;
                if(list[i].password==pass){ failedAttempts=0; return new Customer(list[i]); }
                failedAttempts++;
                return NULL;
            }
        }
        failedAttempts++;
        return NULL;
    }
    Admin* loginAdmin(const string& user,const string& pass){//admin login check krta
        if(user=="MuhammadAayanUmair" && pass=="muhammad2007"){
            failedAttempts=0;
            return new Admin();
        }
        failedAttempts++;
        return NULL;
    }
    bool validateCNIC(const string& c){//cnic ki validity check krta h (13 digits, number h)
        if(c.size()!=13) return false;
        for(size_t i=0;i<c.size();i++) if(!isdigit(c[i])) return false;
        return true;
    }
    bool isLockedOut(){ return failedAttempts>=MAX_ATTEMPTS; }
    void resetAttempts(){ failedAttempts=0; }

    Customer* registerCustomer(CustomerFileManager& cfm){//cinc validation,password validation,gender validation, pir full name, phone, city leke new customer create krta
        CustomerRecord r;
        cout<<"CNIC (13 digits): "; cin>>r.cnic;
        if(!validateCNIC(r.cnic) || cfm.isCNICBlocked(r.cnic)){ cout<<"Invalid or blocked CNIC.\n"; return NULL; }
        vector<CustomerRecord> list=cfm.loadAll();
        for(size_t i=0;i<list.size();i++) if(list[i].cnic==r.cnic){ cout<<"CNIC exists.\n"; return NULL; }
        cout<<"Password (9 chars, 1 uppercase, 1 digit): "; cin>>r.password;

        if(!User::validatePassword(r.password)){ cout<<"Weak password.\n"; return NULL; }

        string confirm; cout<<"Confirm Password: "; cin>>confirm;
        if(confirm!=r.password){ cout<<"Password mismatch.\n"; return NULL; }
        flushLine();
        cout<<"Full Name: "; getline(cin,r.fullName);

        while(true){
            cout<<"Gender (M/F/Other): ";
            getline(cin,r.gender);
            if(r.gender=="M" || r.gender=="F" || r.gender=="Other") break;
            cout<<"Invalid. Enter M, F, or Other.\n";
        }

        cout<<"Phone: "; getline(cin,r.phone);
        cout<<"City: "; getline(cin,r.city);
        r.isBlocked=0;
        list.push_back(r);
        cfm.saveAll(list);
        return new Customer(r);
    }
};

class FilterSession {
    vector<Filter*> pipeline;
    Image* image;
    string ownerCNIC;
    string timestamp;
public:
    FilterSession(Image* img,const string& cnic):image(img),ownerCNIC(cnic){
        timestamp = nowTimestamp();
    }
    ~FilterSession(){ for(size_t i=0;i<pipeline.size();i++) delete pipeline[i]; }//pipeline delete

    FilterSession& addFilter(Filter* f){ pipeline.push_back(f); return *this; }//chain calls k liyai
    void removeFilter(int index){//parameter wale index k hisab se filter ko pipeline se remove krta
        if(index<0 || index>= (int)pipeline.size()) return;
        delete pipeline[index];
        pipeline.erase(pipeline.begin()+index);
    }
    void clearPipeline(){//pele pointers delete pir pipeline clear
        for(size_t i=0;i<pipeline.size();i++) delete pipeline[i];
        pipeline.clear();
    }
    void previewASCII(){//image ka ascii preview print krta
        if(image) image->displayASCII();
    }

    void applyAll(){//pipeline wale filters ko image pe apply krta,ascii priview b print krta hr filter ke baad
        for(size_t i=0;i<pipeline.size();i++){
            cout<<"Applying filter "<<(i+1)<<"/"<<pipeline.size()<<": "<<pipeline[i]->describe()<<" ...\n";
            pipeline[i]->apply(*image);
            image->displayASCII();
        }
    }
    void saveResult(const string& path){ image->save(path); }
    string getPipelineDesc() const{
        string s;
        for(size_t i=0;i<pipeline.size();i++){ if(i) s+=">"; s+=pipeline[i]->describe(); }
        return s;
    }
    string getTimestamp() const { return timestamp; }
};

int main(){
    FilterCatalog catalog;
    CustomerFileManager cfm;
    SessionFileManager sfm;
    ImageFileManager ifm;
    AuthManager auth;

    while(true){
        cout<<"\n==============================\n";
        cout<<" IMAGE FILTER STUDIO\n";
        cout<<"==============================\n";
        cout<<"1. Admin Login\n";
        cout<<"2. Customer Login\n";
        cout<<"3. New Customer? Register here\n";
        cout<<"4. Exit\n";
        cout<<"Your choice: ";
        int choice;
        if(!(cin>>choice)){ flushLine(); continue; }
        if(choice==4) break;

        if(choice==1){
            string user,pass; 
            cout<<"Admin username: ";
            cin>>user; 
            cout<<"Password: ";
            cin>>pass;
            Admin* admin = auth.loginAdmin(user,pass);
            if(!admin){ cout<<"Invalid admin login.\n"; continue; }
            int ch;
            do{
                cout<<"\n=== ADMIN PANEL ===\n";
                cout<<"1. Manage Filter Catalog\n";
                cout<<"2. Manage Customers\n";
                cout<<"3. View All Sessions\n";
                cout<<"4. Logout\n";
                cout<<"Choice: ";
                if(!(cin>>ch)){ flushLine(); continue; }
                if(ch==1) admin->manageFilterCatalog(catalog);
                else if(ch==2) admin->manageCustomers(cfm);
                else if(ch==3) admin->viewAllSessions(sfm);
            }while(ch!=4);
            delete admin;
        }

        if(choice==2){
            string cnic,pass;
            cout<<"CNIC: ";
            cin>>cnic;
            cout<<"Password: ";
            cin>>pass;
            Customer* cust = auth.loginCustomer(cnic,pass,cfm);
            if(!cust){ 
                if(auth.isLockedOut()){ cout<<"Locked out (3 failed attempts).\n"; auth.resetAttempts(); }
                else cout<<"Login failed or blocked.\n";
                continue;
            }

            vector<string> history = sfm.loadByCNIC(cust->getCNIC());
            cust->setSessionCount((int)history.size());

            Image* currentImage=NULL;
            FilterSession* session=NULL;

            int ch;
            do{
                cout<<"\n=== CUSTOMER PANEL ===\n";
                cout<<"Welcome, "<<cust->getFullName()<<"\n";
                cout<<"Sessions completed: "<<cust->getSessionCount()<<"\n";
                cout<<"1. Browse Filter Catalog\n";
                cout<<"2. Load Image\n";
                cout<<"3. Build Filter Pipeline\n";
                cout<<"4. Apply Pipeline & Save Result\n";
                cout<<"5. View My Session History\n";
                cout<<"6. Logout\n";
                cout<<"Choice: ";
                if(!(cin>>ch)){ flushLine(); continue; }

                if(ch==1){
                    catalog.displayAll();
                }
                else if(ch==2){
                    if(currentImage){ delete currentImage; currentImage=NULL; }
                    cout<<"=== Load Image ===\n";
                    string path;
                    flushLine();
                    cout<<"Path: ";
                    getline(cin, path);
                    path = stripQuotes(path);

                    currentImage = ifm.loadImage(path);
                    if(!currentImage){ cout<<"Failed to load image.\n"; }
                    else { cout<<"Image loaded.\n"; currentImage->displayASCII(); }

                    if(session){ delete session ; session=NULL; }
                    if(currentImage) session = new FilterSession(currentImage, cust->getCNIC());
                }
                else if(ch==3){
                    if(!session){ cout<<"Load an image first.\n"; continue; }

                    int id;
                    cout<<"=== Build Filter Pipeline ===\n";
                    catalog.displayAll();
                    cout<<"Enter filter ID to add (0 to finish): ";
                    while(cin>>id && id!=0){
                        Filter* base = catalog.getFilter(id);
                        if(!base || !base->isActive()){ cout<<"Invalid or disabled.\n"; }
                        else{
                            if(id==3){
                                int amt; cout<<"Enter brightness amount (-100 to +100): "; cin>>amt;
                                session->addFilter(new BrightnessFilter(amt));
                            } else {
                                session->addFilter(base->clone());
                            }
                            cout<<"Added.\n";
                        }
                        cout<<"Enter filter ID to add (0 to finish): ";
                    }
                }
                else if(ch==4){
                    if(!session){ cout<<"Load an image first.\n"; continue; }
                    session->applyAll();
                    cout<<"Save result? (y/n): ";
                    char yn; cin>>yn;
                    if(yn=='y'||yn=='Y'){
                        string out = cust->getCNIC()+"_"+session->getTimestamp()+".png";
                        try{
                            session->saveResult(out);
                            cout<<"Saved: "<<out<<"\n";
                            string rec = cust->getCNIC()+"|"+session->getTimestamp()+"|"+session->getPipelineDesc()+"|"+out;
                            sfm.appendSession(rec);
                            cust->setSessionCount(cust->getSessionCount()+1);
                        }catch(exception& e){
                            cout<<"Save failed: "<<e.what()<<"\n";
                        }
                    }
                }
                else if(ch==5){
                    vector<string> list=sfm.loadByCNIC(cust->getCNIC());
                    for(size_t i=0;i<list.size();i++) cout<<list[i]<<"\n";
                }
            }while(ch!=6);

            delete session;
            delete currentImage;
            delete cust;
        }

        if(choice==3){
            Customer* c = auth.registerCustomer(cfm);
            if(c){ cout<<"Registered successfully. You can log in now.\n"; delete c; }
        }
    }

    cout<<"Goodbye!\n";
    return 0;
}