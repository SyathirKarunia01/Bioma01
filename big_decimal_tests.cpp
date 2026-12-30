// Runs in the existing calculator worker, never from an ISR.
#include "big_decimal.h"
#include "number_formatter.h"
#include <Arduino.h>
#include <esp_heap_caps.h>

unsigned bigDecimalTests(){
  unsigned passed=0,failed=0;
  auto report=[&](const char* name,const char* expr,const char* actual,
                  const char* expected,const char* error,bool ok){
    if(ok)++passed;else ++failed;
    Serial.printf("[BigDecimal %u] %s %s: %.80s => %.80s; expected %.80s; error=%s\n",
                  passed+failed,ok?"PASS":"FAIL",name,expr,actual,expected,error?error:"none");
    vTaskDelay(1);
  };
  CalculatorPrecisionSettings cfg;cfg.format=1;
  auto eval=[&](const char* name,const char* expr,const char* expected,
                const char* error=nullptr,bool rad=false,bool rounded=false,bool approx=false){
    BigNumberParser p(expr,rad,cfg);
    const auto r=p.evaluate();const auto actual=r.plain();
    const bool ok=error?(!r.valid()&&p.error&&std::strcmp(error,p.error)==0):
      (!p.error&&r.valid()&&actual==expected&&(!rounded||p.rounded)&&(!approx||p.approx));
    report(name,expr,r.valid()?actual.c_str():"<invalid>",error?error:expected,p.error,ok);
  };
  const struct {const char* expression;const char* expected;const char* error=nullptr;} vectors[]={
    {"sqrt(81)","9"},{"log(100)","2"},{"ln(1)","0"},{"exp(0)","1"},{"10/4","2.5"},{"sin(30)","0.5"},{"exp(-1000)",nullptr,"SCIENCE RANGE"},{"0+0","0"},{"999+1","1000"},{"123456789+987654321","1111111110"},
    {"1000-1","999"},{"1-1000","-999"},{"-10-(-5)","-5"},
    {"123*456","56088"},{"0.1+0.2","0.3"},{"0.5*0.5","0.25"},
    {"10.5/2","5.25"},{"-7%3","-1"},{"1/3","0.33333333333333333333"},
    {"-2^2","-4"},{"2^3^2","512"},{"2^-3","0.125"},{"0^0","1"},
    {"(2+3)*4","20"},{"2+3*4","14"},{"abs(-5)","5"},
    {"1/0",nullptr,"DIVISION BY ZERO"},{"0^-1",nullptr,"DIVISION BY ZERO"},{"1%0",nullptr,"DIVISION BY ZERO"},{"(2",nullptr,"MISSING )"},
    {"1..25",nullptr,"OPERATOR/SEPARATOR"},{"2*",nullptr,"INVALID EXPRESSION"},{"tan(90)",nullptr,"TAN UNDEFINED"},
    {"",nullptr,"INVALID EXPRESSION"},{"sqrt(-1)",nullptr,"NEGATIVE ROOT"},
    {"log(0)",nullptr,"LOG NEEDS X > 0"},{"ln(-1)",nullptr,"LOG NEEDS X > 0"},
    {"4^0.5",nullptr,"INTEGER POWER <=4096"},{"7%-3","1"},{"-7%-3","-1"},
    {"0/3","0"},{"0%-3","0"},{"0.000000000000000000000000000001*2","0.000000000000000000000000000002"},
    {"999999999999999999999999999999+1","1000000000000000000000000000000"}
  };
  for(const auto& v:vectors)eval("expression",v.expression,v.expected,v.error);
  eval("carry","999999999999+1","1000000000000");
  eval("borrow","1000000000000-1","999999999999");
  eval("product","999999999*999999999","999999998000000001");
  eval("scale","0.0001*0.0001","0.00000001");
  eval("negative","-5+3","-2");eval("negative","-5-3","-8");
  eval("negative","-5*-3","15");eval("negative","-10/3","-3.33333333333333333333");
  eval("remainder","10%3","1");eval("remainder","-10%3","-1");
  eval("precedence","2^-2","0.25");eval("scale","1.2+3.45","4.65");
  eval("normalize","-000.0000000000000000","0");
  eval("normalize","0001.2345000000000000","1.2345");
  eval("power limit","2^(4097)",nullptr,"INTEGER POWER <=4096");
  eval("domain","log(-10)",nullptr,"LOG NEEDS X > 0");
  eval("root","sqrt(144)","12",nullptr,false,false,true);
  eval("radians","sin(1.5707963267948966)","1",nullptr,true,false,true);
  cfg.precision=0;
  eval("scientific places","sqrt(2)","1.4142135624",nullptr,false,true,true);
  eval("scientific places","ln(2)","0.6931471806",nullptr,false,true,true);
  eval("scientific places","exp(1)","2.7182818285",nullptr,false,true,true);
  eval("degrees","cos(60)","0.5",nullptr,false,false,true);
  cfg.precision=1;
  for(unsigned cap=0;cap<3;++cap){
    cfg.input=cfg.output=cap;
    const std::string max(cfg.capacity(cap),'9');
    eval("capacity exact",max.c_str(),max.c_str());
    eval("input capacity",(max+"9").c_str(),nullptr,"INPUT DIGIT LIMIT");
    eval("output capacity",(max+"+1").c_str(),nullptr,"RESULT DIGIT LIMIT");
  }
  {
    using namespace BigNumber;
    const Digits max(workDigits,'9'),power="1"+Digits(workDigits-1,'0');
    const auto overflow=add(max,"1");
    report("raw capacity","max+1",overflow.empty()?"rejected":"accepted","rejected",nullptr,overflow.empty());
    const auto prod=multiply(power,"1");
    report("raw capacity","10^3501 * 1",prod==power?"exact":"wrong","exact",nullptr,prod==power);
    Digits rem="00100";const auto q=divide(rem,"0007",rem);
    const auto actual=q+","+rem;
    report("raw division","00100 / 0007 (aliased remainder)",actual.c_str(),"14,2",nullptr,actual=="14,2");
    const auto zero=NumberFormatter::format("-1234.5",0,false);
    report("grouping off","-1234.5",zero.c_str(),"-1234,5",nullptr,zero=="-1234,5");
  }
  eval("radians","sin(pi/6)","0.5",nullptr,true,false,true);
  {
    BigNumberParser p("sin(30)+cos(60)",false,cfg);const auto r=p.evaluate();
    const auto text=r.plain();char* end=nullptr;const double x=std::strtod(text.c_str(),&end);
    report("trig tolerance","sin(30)+cos(60)",text.c_str(),"1 +/- 1e-12",p.error,
      !p.error&&p.approx&&r.valid()&&end!=text.c_str()&&!*end&&std::isfinite(x)&&std::fabs(x-1)<=1e-12);
  }
  {
    BigNumber::Digits rem="1";const auto q=BigNumber::divide("42","000",rem);
    report("raw division","42/000",q.empty()&&rem.empty()?"rejected":"not rejected",
           "rejected",nullptr,q.empty()&&rem.empty());
  }
  for(const auto& v:{"1234567.89","-987654.32","-1234.5e+1234","nan","inf","1.2e-9999","1234.5e+"}){
    const unsigned i= std::strcmp(v,"1234567.89")==0?1:0;
    const char* expected=std::strcmp(v,"1234567.89")==0?"1,234,567.89":
      std::strcmp(v,"-987654.32")==0?"-987.654,32":std::strcmp(v,"-1234.5e+1234")==0?"-1.234,5e+1234":
      std::strcmp(v,"1.2e-9999")==0?"1,2e-9999":v;
    const auto actual=NumberFormatter::format(v,i,true);
    report("formatter",v,actual.c_str(),expected,nullptr,actual==expected);
  }
  const char* negative[]={"-0.0000000001","0","-0.0000000001","0","0"};
  const char* positive[]={"0.0000000001","0","0","0.0000000001","0"};
  cfg.precision=0;
  for(unsigned mode=0;mode<5;++mode){
    char name[32];std::snprintf(name,sizeof name,"rounding mode %u",mode);
    cfg.rounding=mode;
    eval(name,"-1/20000000000",negative[mode],nullptr,false,true);
    eval(name,"1/20000000000",positive[mode],nullptr,false,true);
  }
  cfg.rounding=1;eval("odd tie","3/20000000000","0.0000000002",nullptr,false,true);
  cfg.rounding=5;eval("invalid settings","1",nullptr,"INVALID PRECISION SETTINGS");
  cfg.rounding=0;cfg.format=0;eval("Indonesian decimal","0,1+0,2","0.3");cfg.format=1;
  for(unsigned precision=0;precision<5;++precision){
    cfg.precision=precision;
    const unsigned places[]={10,20,50,100,500};
    const auto expected="0."+std::string(places[precision],'3');
    eval("precision","1/3",expected.c_str(),nullptr,false,true);
  }
  eval("input length",std::string(4097,'1').c_str(),nullptr,"INPUT TOO LONG");
  eval("nesting",(std::string(17,'(')+"1"+std::string(17,')')).c_str(),nullptr,"NESTING LIMIT");
  cfg.precision=1;
  auto repeat=[&](){
    unsigned mismatch=0;const auto start=micros();
    for(unsigned i=0;i<64;++i){
      BigNumberParser p("(99999999999999999999+1)/4",false,cfg);const auto r=p.evaluate();
      if(p.error||!r.valid()||r.plain()!="25000000000000000000")++mismatch;
      vTaskDelay(1);
    }
    Serial.printf("[BigDecimal stress] 64 iterations, %lu us including yields, free=%zu, largest=%zu\n",
      static_cast<unsigned long>(micros()-start),heap_caps_get_free_size(MALLOC_CAP_8BIT),
      heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return mismatch;
  };
  Serial.printf("[BigDecimal stress baseline] free=%zu, largest=%zu\n",
    heap_caps_get_free_size(MALLOC_CAP_8BIT),heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  const auto first=repeat();const auto second=repeat();
  const auto mismatches=std::to_string(first+second);
  report("repeat","128 evaluations",mismatches.c_str(),"0",nullptr,first+second==0);
  Serial.printf("[BigDecimal] %u passed, %u failed\n",passed,failed);
  return failed;
}
