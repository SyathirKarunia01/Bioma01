#pragma once
#include <cstring>
#include "lab_math.h"
namespace Scientific {
struct Parser {
 const char* p; bool rad; const char* err=nullptr; int depth=0;
 double bad(const char* s){if(!err)err=s;return 0;}
 double check(double v){return std::isfinite(v)?v:bad("DOMAIN OR OVERFLOW");}
 bool eat(char c){while(*p==' ')++p;if(*p!=c)return false;++p;return true;}
 double call(const char* s,double x){
  double a=rad?x:x*Lab::pi/180, k=rad?1:180/Lab::pi;
  if(!strcmp(s,"sin"))return sin(a);if(!strcmp(s,"cos"))return cos(a);if(!strcmp(s,"tan"))return fabs(cos(a))<1e-15?bad("TAN UNDEFINED"):tan(a);
  if(!strcmp(s,"asin"))return asin(x)*k;if(!strcmp(s,"acos"))return acos(x)*k;if(!strcmp(s,"atan"))return atan(x)*k;
  if(!strcmp(s,"sinh"))return sinh(x);if(!strcmp(s,"cosh"))return cosh(x);if(!strcmp(s,"tanh"))return tanh(x);
  if(!strcmp(s,"log"))return log10(x);if(!strcmp(s,"ln"))return log(x);if(!strcmp(s,"exp")||!strcmp(s,"expd")){double y=!strcmp(s,"exp")?exp(x):pow(10.,x);return y?y:bad("UNDERFLOW");}
  if(!strcmp(s,"sqrt"))return sqrt(x);if(!strcmp(s,"cbrt"))return cbrt(x);if(!strcmp(s,"abs"))return fabs(x);if(!strcmp(s,"inv"))return x?1/x:bad("DIVISION BY ZERO");
  return bad("UNKNOWN FUNCTION");
 }
 double atom(){while(*p==' ')++p;if(eat('(')){double x=expr();if(!eat(')'))return bad("MISSING )");return x;}
  if(*p>='a'&&*p<='z'){char s[8]{};int n=0;while(*p>='a'&&*p<='z'&&n<7)s[n++]=*p++;if(!strcmp(s,"pi"))return Lab::pi;if(!strcmp(s,"e"))return exp(1.);if(!eat('('))return bad("EXPECTED (");double x=expr();if(!eat(')'))return bad("MISSING )");return check(call(s,x));}
  if((*p<'0'||*p>'9')&&*p!='.')return bad("EXPECTED NUMBER");char* end;errno=0;double x=strtod(p,&end);if(end==p||errno==ERANGE)return bad("NUMBER OUT OF RANGE");p=end;return check(x);}
 double unary(){if(err)return 0;if(depth>=16)return bad("NESTING LIMIT");++depth;double x;
  if(eat('-'))x=-unary();else if(eat('+'))x=unary();else{x=atom();while(!err){if(eat('%')){double y=x/100;if(x&&!y)bad("UNDERFLOW");x=y;}else if(eat('!')){if(x<0||x>170||floor(x)!=x){bad("FACTORIAL: 0..170");break;}int n=int(x);x=1;for(int i=2;i<=n;++i)x*=i;}else break;}if(!err&&eat('^')){double y=unary();if(!x&&y<0)bad("DIVISION BY ZERO");double z=pow(x,y);if(x&&!z)bad("UNDERFLOW");x=check(z);}}
  --depth;return x;}
 double term(){double x=unary();while(!err){if(eat('*')){double y=unary(),z=x*y;if(x&&y&&!z)bad("UNDERFLOW");x=check(z);}else if(eat('/')){double y=unary();if(!y)return bad("DIVISION BY ZERO");double z=x/y;if(x&&!z)bad("UNDERFLOW");x=check(z);}else break;}return x;}
 double expr(){double x=term();while(!err){if(eat('+'))x=check(x+term());else if(eat('-'))x=check(x-term());else break;}return x;}
 double run(){double v=expr();while(*p==' ')++p;if(*p)bad("UNEXPECTED TOKEN");return v;}
};
}
