#pragma once
#include <string>
namespace devops::detail {
struct Json {
    const std::string& s; size_t p=0;
    void ws(){while(p<s.size()&&(s[p]==' '||s[p]=='\t'||s[p]=='\r'||s[p]=='\n'))++p;}
    bool token(char c){ws();if(p==s.size()||s[p]!=c)return false;++p;return true;}
    bool literal(const char* v){ws();std::string t(v);if(s.compare(p,t.size(),t)!=0)return false;p+=t.size();return true;}
    bool string(std::string& out,size_t limit=1024,bool strict=false){
        out.clear();if(!token('"'))return false;
        while(p<s.size()){
            char c=s[p++];if(c=='"')return true;
            if(static_cast<unsigned char>(c)<32)return false;
            if(c=='\\'){
                if(p==s.size())return false;
                c=s[p++];
                if(c=='u'){
                    unsigned cp=0;
                    for(int i=0;i<4;++i){
                        if(p==s.size())return false;
                        char h=s[p++];unsigned n=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:16;
                        if(n==16)return false;
                        cp=cp*16+n;
                    }
                    c=cp>=32&&cp<=126?char(cp):'?';
                }else if(c=='n'||c=='r'||c=='t'||c=='b'||c=='f')c=' ';
                else if(c!='"'&&c!='\\'&&c!='/')return false;
            }
            if(out.size()<limit)out+=c;else if(strict)return false;
        }
        return false;
    }
    bool number(std::string& out){
        ws();size_t begin=p;
        if(p<s.size()&&s[p]=='-')++p;
        if(p==s.size()||s[p]<'0'||s[p]>'9')return false;
        if(s[p]=='0')++p;else while(p<s.size()&&s[p]>='0'&&s[p]<='9')++p;
        auto digits=[&](){size_t b=p;while(p<s.size()&&s[p]>='0'&&s[p]<='9')++p;return p>b;};
        if(p<s.size()&&s[p]=='.'){++p;if(!digits())return false;}
        if(p<s.size()&&(s[p]=='e'||s[p]=='E')){++p;if(p<s.size()&&(s[p]=='+'||s[p]=='-'))++p;if(!digits())return false;}
        out=s.substr(begin,p-begin);return true;
    }
    bool skip(unsigned depth=0){
        ws();if(depth>32||p==s.size())return false;std::string v;
        if(s[p]=='"')return string(v);
        if(s[p]=='{'||s[p]=='['){
            bool obj=s[p++]=='{';char end=obj?'}':']';
            if(token(end))return true;
            do{if(obj&&(!string(v)||!token(':')))return false;if(!skip(depth+1))return false;if(token(end))return true;}while(token(','));
            return false;
        }
        return literal("null")||literal("true")||literal("false")||number(v);
    }
};
}
