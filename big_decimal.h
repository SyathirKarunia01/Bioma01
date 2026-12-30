#pragma once
#include <string>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <limits>
#include <utility>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

namespace BigNumber {
using Digits=std::string; // unsigned, most significant first
inline void trim(Digits& a){if(a.empty())return;auto i=a.find_first_not_of('0');if(i==Digits::npos)a="0";else if(i)a.erase(0,i);}
constexpr size_t workDigits=3502;
inline bool valid(const Digits& d){return !d.empty()&&d.size()<=workDigits&&d.find_first_not_of("0123456789")==Digits::npos;}
// Invalid magnitudes are unordered (2), never equal.
inline int cmp(const Digits& a,const Digits& b){
  if(!valid(a)||!valid(b))return 2;
  size_t i=a.find_first_not_of('0'),j=b.find_first_not_of('0');
  if(i==Digits::npos)i=a.size();
  if(j==Digits::npos)j=b.size();
  size_t n=a.size()-i,m=b.size()-j;
  if(n!=m)return n<m?-1:1;
  int c=a.compare(i,n,b,j,m);return (c>0)-(c<0);
}
inline Digits add(const Digits& a,const Digits& b,bool sub=false){
  if(!valid(a)||!valid(b)||(sub&&cmp(a,b)<0))return {};
  int i=a.size(),j=b.size(),carry=0;Digits r(std::max(i,j)+1,'0');
  for(int k=r.size()-1;k>=0;--k){int x=(i?a[--i]-'0':0)+(sub?-1:1)*(j?b[--j]-'0':0)+carry;carry=x<0?-1:x/10;r[k]='0'+(x+10)%10;}trim(r);return r.size()<=workDigits?std::move(r):Digits{};
}
inline Digits multiply(const Digits& a,const Digits& b){
  if(!valid(a)||!valid(b))return {};
  const auto i=a.find_first_not_of('0'),j=b.find_first_not_of('0');
  if(i==Digits::npos||j==Digits::npos)return "0";
  if(i||j)return multiply(a.substr(i),b.substr(j));
  // The leading product digit can be zero; check the trimmed result.
  if(a.size()+b.size()>workDigits+1)return {};
  Digits r(a.size()+b.size(),'0');
  for(int i=int(a.size())-1;i>=0;--i){int carry=0;for(int j=int(b.size())-1;j>=0;--j){int k=i+j+1,x=(a[i]-'0')*(b[j]-'0')+r[k]-'0'+carry;r[k]='0'+x%10;carry=x/10;}r[i]='0'+carry;if((i&15)==0&&a.size()*b.size()>4096)vTaskDelay(1);}
  trim(r);return r.size()<=workDigits?std::move(r):Digits{};
}
inline Digits divide(const Digits& a,const Digits& b,Digits& rem){
  if(!valid(a)||!valid(b)||b.find_first_not_of('0')==Digits::npos){rem.clear();return {};}
  Digits divisor=b;trim(divisor);
  Digits q,r="0";q.reserve(a.size());r.reserve(std::min(a.size(),divisor.size()+1));
  unsigned k=0;
  for(char c:a){
    if(r=="0")r[0]=c;else r+=c;
    unsigned d=0;
    // r starts below 10 * divisor, so at most nine subtractions are needed.
    while(r.size()>divisor.size()||(r.size()==divisor.size()&&r>=divisor)){
      size_t j=divisor.size();int borrow=0;
      for(size_t i=r.size();i;){
        --i;int x=r[i]-'0'-(j?divisor[--j]-'0':0)-borrow;
        borrow=x<0;r[i]=char('0'+x+10*borrow);
      }
      trim(r);++d;
    }
    q+=char('0'+d);
    if((++k&15)==0)vTaskDelay(1);
  }
  trim(q);rem=std::move(r);return q;
}
}
struct BigDecimal {
  BigNumber::Digits d="0";int scale=0;bool neg=false;
  bool valid()const{return BigNumber::valid(d)&&scale>=0&&scale<=int(BigNumber::workDigits);}
  void normalize(){if(!valid()){d.clear();return;}BigNumber::trim(d);if(d=="0"){neg=false;scale=0;return;}while(scale&&d.back()=='0'){d.pop_back();--scale;}}
  std::string plain()const{if(!valid())return {};std::string s=d;if(scale){if(int(s.size())<=scale)s.insert(0,scale+1-s.size(),'0');s.insert(s.size()-scale,1,'.');}if(neg)s.insert(0,1,'-');return s;}
  static BigDecimal parse(const std::string& s,char point='.'){
    BigDecimal x;x.d.clear();bool fraction=false;
    if((point!='.'&&point!=',')||s.empty()||s.size()>BigNumber::workDigits+2)return x;
    x.d.reserve(std::min(s.size(),BigNumber::workDigits));
    for(size_t i=0;i<s.size();++i){char c=s[i];
      if(i==0&&(c=='-'||c=='+'))x.neg=c=='-';
      else if(c==point&&!fraction)fraction=true;
      else if(c>='0'&&c<='9'){if(x.d.size()==BigNumber::workDigits){x.d.clear();return x;}x.d+=c;if(fraction)++x.scale;}
      else{x.d.clear();return x;}}
    x.normalize();return x;
  }
};
struct CalculatorPrecisionSettings {
  unsigned format=0,precision=1,rounding=0,input=2,output=2,grouping=1;
  bool valid()const{return format<2&&precision<5&&rounding<5&&input<3&&output<3&&grouping<2;}
  unsigned places()const{const unsigned p[]={10,20,50,100,500};return precision<5?p[precision]:0;}
  unsigned capacity(unsigned i)const{const unsigned p[]={128,1024,3000};return i<3?p[i]:0;}
};
namespace BigNumberRounding {
inline bool increment(unsigned mode,const std::string& q,const std::string& r,const std::string& b,bool negative){
  if(mode>4||!BigNumber::valid(q)||!BigNumber::valid(r)||!BigNumber::valid(b)||BigNumber::cmp(r,"0")==0||BigNumber::cmp(r,b)>=0)return false;
  if(mode==2)return negative; // toward negative infinity
  if(mode==3)return !negative; // toward positive infinity
  if(mode==4)return false; // toward zero
  int c=BigNumber::cmp(r,BigNumber::add(b,r,true));return c>0||(c==0&&(mode==0||(q.back()-'0')%2));
}
}
class BigNumberParser {
  using D=BigDecimal;
  const char* p;bool rad;const CalculatorPrecisionSettings cfg;
  size_t work=0;
  bool charge(size_t n){if(n>6000000-work){fail("RESOURCE LIMIT");return false;}work+=n;return true;}
  int depth=0;unsigned operations=0;
  D fail(const char* s){if(!error)error=s;D invalid;invalid.d.clear();return invalid;}
  char peek(){while(std::isspace(static_cast<unsigned char>(*p)))++p;return *p;}
  bool take(char c){if(peek()!=c)return false;++p;return true;}
  static bool digit(char c){return c>='0'&&c<='9';}
  static bool align(D& a,D& b){
    const int scale=std::max(a.scale,b.scale);
    const auto fits=[scale](const D& x){
      return x.d=="0"||x.d.size()+size_t(scale-x.scale)<=BigNumber::workDigits;
    };
    if(!fits(a)||!fits(b))return false;
    if(a.d!="0")a.d.append(scale-a.scale,'0');
    if(b.d!="0")b.d.append(scale-b.scale,'0');
    a.scale=b.scale=scale;
    return true;
  }
  D arithmetic(D a,D b,char op){
    using namespace BigNumber;
    if(error)return {};
    if(!a.valid()||!b.valid())return fail("INVALID NUMBER");
    if(++operations>3000)return fail("TOO MANY OPERATIONS");
    if((operations&7)==0)vTaskDelay(1);
    if(op=='*'){if(a.d=="0"||b.d=="0")return {};if(a.d=="1"&&!a.scale){b.neg^=a.neg;return bounded(b);}if(b.d=="1"&&!b.scale){a.neg^=b.neg;return bounded(a);}if(!charge(a.d.size()*b.d.size()))return {};a.scale+=b.scale;a.neg^=b.neg;a.d=multiply(a.d,b.d);}
    else if(op=='/'||op=='%'){
      if(b.d=="0")return fail("DIVISION BY ZERO");
      if(a.d=="0")return {};
      if(!align(a,b))return fail("RESULT DIGIT LIMIT");
      Digits rem;
      if(!charge((a.d.size()+(op=='/'?cfg.places():0))*b.d.size()))return {};
      if(op=='/'){unsigned n=cfg.places();if(a.d.size()+n>workDigits)return fail("RESULT DIGIT LIMIT");if(a.d!="0")a.d.append(n,'0');a.d=divide(a.d,b.d,rem);a.neg^=b.neg;a.scale=n;if(a.d.empty())return fail("RESULT DIGIT LIMIT");
        if(rem!="0"){rounded=true;if(BigNumberRounding::increment(cfg.rounding,a.d,rem,b.d,a.neg))a.d=add(a.d,"1");}}
      else{if(divide(a.d,b.d,rem).empty())return fail("RESULT DIGIT LIMIT");a.d=rem;}
    }else{
      if(!align(a,b))return fail("RESULT DIGIT LIMIT");if(op=='-')b.neg=!b.neg;
      if(a.neg==b.neg)a.d=add(a.d,b.d);
      else if(cmp(a.d,b.d)>=0)a.d=add(a.d,b.d,true);
      else{a.d=add(b.d,a.d,true);a.neg=b.neg;}
    }
    return bounded(a);
  }
  D bounded(D a){a.normalize();if(!a.valid())return fail("RESULT DIGIT LIMIT");return std::max(int(a.d.size()),a.scale+1)>int(cfg.capacity(cfg.output))?fail("RESULT DIGIT LIMIT"):a;}
  D sum(){D a=product();while(!error){char c=peek();if(c!='+'&&c!='-')break;++p;D b=product();a=arithmetic(a,b,c);}return a;}
  D product(){D a=unary();while(!error){char c=peek();if(c!='*'&&c!='/'&&c!='%')break;++p;D b=unary();a=arithmetic(a,b,c);}return a;}
  D unary(){
    if(++depth>16){--depth;return fail("NESTING LIMIT");}
    D a;
    if(take('-')){a=unary();if(a.d!="0")a.neg=!a.neg;}
    else if(take('+'))a=unary();
    else{a=atom();if(!error&&take('^')){D b=unary();if(error)a=fail(error);
      else if(b.scale||b.d.size()>4||atoi(b.d.c_str())>4096)a=fail("INTEGER POWER <=4096");
      else{unsigned n=atoi(b.d.c_str());D r=D::parse("1");while(n&&!error){if(n&1)r=arithmetic(r,a,'*');n>>=1;if(n)a=arithmetic(a,a,'*');}a=b.neg?arithmetic(D::parse("1"),r,'/'):r;}}}
    --depth;return a;
  }
  D atom(){
    if(take('(')){D x=sum();return take(')')?x:fail("MISSING )");}
    const char point=cfg.format?'.':',';char c=peek();const char* start=p;
    if(digit(c)||c==point){size_t n=0;while(digit(*p)){++n;++p;}if(*p==point){++p;while(digit(*p)){++n;++p;}}
      if(!n)return fail("INVALID DECIMAL");if(n>cfg.capacity(cfg.input))return fail("INPUT DIGIT LIMIT");return bounded(D::parse(std::string(start,p),point));}
    if(isalpha((unsigned char)*p)||*p=='_')while(isalnum((unsigned char)*p)||*p=='_')++p;
    std::string name(start,p);for(char& ch:name)ch=tolower((unsigned char)ch);
    if(name=="pi"||name=="e"){approx=true;return bounded(D::parse(name=="pi"?"3.14159265358979323846264338327950288419716939937510":"2.71828182845904523536028747135266249775724709369995"));}
    if(!take('('))return fail("INVALID EXPRESSION");D a=sum();if(!take(')'))return fail("MISSING )");if(error)return {};
    if(name=="abs"){a.neg=false;return a;}
    if(name=="sqrt"&&a.neg)return fail("NEGATIVE ROOT");
    if((name=="log"||name=="ln")&&(a.neg||a.d=="0"))return fail("LOG NEEDS X > 0");
    const auto text=a.plain();char* end=nullptr;
    errno=0;
    const double x=std::strtod(text.c_str(),&end);double y;constexpr double pi=3.14159265358979323846;
    if(errno==ERANGE||end==text.c_str()||*end||!std::isfinite(x)||(std::fabs(x)<std::numeric_limits<double>::min()&&a.d!="0"))return fail("SCIENCE RANGE");
    if((name=="sin"||name=="cos"||name=="tan")&&fabs(x)>1e9)return fail("SCIENCE RANGE");
    double angle=rad?fmod(x,2*pi):fmod(x,360)*pi/180;
    if(name=="sin")y=sin(angle);else if(name=="cos")y=cos(angle);else if(name=="tan"){if(fabs(cos(angle))<1e-12)return fail("TAN UNDEFINED");y=tan(angle);}
    else if(name=="sqrt")y=sqrt(x);else if(name=="log")y=log10(x);else if(name=="ln")y=log(x);else if(name=="exp")y=exp(x);else return fail("UNKNOWN FUNCTION");
    if(!std::isfinite(y)||(y!=0&&std::fabs(y)<std::numeric_limits<double>::min())||(name=="exp"&&y==0))return fail("SCIENCE RANGE");
    // Retain the existing 15 significant digit approximation, then apply
    // the user's decimal-place ceiling and rounding to that approximation.
    char buf[48];const int len=snprintf(buf,sizeof buf,"%.14e",y);
    if(len<=0||size_t(len)>=sizeof buf)return fail("SCIENCE RANGE");
    char* ep=strchr(buf,'e');if(!ep)return fail("SCIENCE RANGE");
    const int exponent=atoi(ep+1);*ep=0;
    D d=D::parse(buf);if(!d.valid())return fail("SCIENCE RANGE");
    if(d.d!="0")d.scale-=exponent;
    if(d.scale<0){d.d.append(-d.scale,'0');d.scale=0;}
    const int places=cfg.places();
    if(d.scale>places){
      const size_t cut=d.scale-places;
      if(d.d.size()<cut)d.d.insert(0,cut-d.d.size(),'0');
      const size_t split=d.d.size()-cut;
      const auto remainder=d.d.substr(split);
      d.d.resize(split);if(d.d.empty())d.d="0";
      if(remainder.find_first_not_of('0')!=std::string::npos){
        rounded=true;
        if(BigNumberRounding::increment(cfg.rounding,d.d,remainder,"1"+std::string(cut,'0'),d.neg))
          d.d=BigNumber::add(d.d,"1");
      }
      d.scale=places;
    }
    approx=true;return bounded(d);
  }
public:
  const char* error=nullptr;bool approx=false,rounded=false;
  BigNumberParser(const char* s,bool radians,const CalculatorPrecisionSettings& c):p(s),rad(radians),cfg(c){}
  D evaluate(){
    if(!cfg.valid())return fail("INVALID PRECISION SETTINGS");
    if(!p)return fail("INVALID EXPRESSION");
    size_t len=0;while(len<=4096&&p[len])++len;
    if(len>4096)return fail("INPUT TOO LONG");
    D a=sum();if(!error&&peek())return fail("OPERATOR/SEPARATOR");
    if(error)return fail(error);return a;
  }
};
