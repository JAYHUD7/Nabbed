#include "../craft.h"
#include <cstdio>
using namespace cut; int bad=0,n=0;
#define OK(x) do{n++; if(!(x)){bad++;printf("BAD line %d: %s\n",__LINE__,#x);}}while(0)
bool eq(double a,double b,double e=1e-3){return std::fabs(a-b)<e;}
std::vector<std::pair<double,double>> keeps(const std::string& plan){ std::vector<std::pair<double,double>> v; ask::J j; if(!ask::parse(plan,j)) return v; if(auto* k=j.get("keep")) for(auto& x:k->a) v.push_back({x.get("from")->n,x.get("to")->n}); return v; }
int count(const std::string& plan,const char* key){ ask::J j; if(!ask::parse(plan,j)) return -1; auto* k=j.get(key); return k?int(k->a.size()):-1; }
double total(const std::string& plan){ double s=0; for(auto& x:keeps(plan)) s+=x.second-x.first; return s; }
Project one(double secs){ Project p; p.files={L"C:\\a\\x.mp4"}; Part a; a.from=0; a.to=secs; p.parts={a}; return p; }
int main(){
 // a 40 s clip: walking, a run of three kills, a lone kill much later, then a death
 std::vector<craft::Moment> seen={{9.0,"kill","guess",false},{20.2,"headshot","headshot",false},{21,"kill","",false},{30,"dull","walking",false},{36.5,"death","",false}};
 auto v=craft::merge({20,22.5,24},{36.4},seen,40);
 OK(v.size()==4); OK(v[0].t==20&&v[0].sure&&v[0].note=="headshot"); OK(v[3].kind=="death"); for(auto& m:v) OK(m.kind!="dull"&&m.t!=9.0);   // the feed's kills win; the AI's extra guess at 9 s is dropped
 { auto c=craft::build(v,40,{}); auto k=keeps(c.plan); OK(k.size()==1); OK(eq(k[0].first,18.5)&&eq(k[0].second,25)); OK(count(c.plan,"slow")==1&&count(c.plan,"zoom")==0); OK(c.said.find(L"3 kills")!=std::wstring::npos);
   Project p=one(40); OK(ask::plan(p,c.plan,40).ok); }
 { craft::Knobs k; k.slow=0; auto c=craft::build(v,40,k); OK(count(c.plan,"slow")==0); }                       // no slow-mo
 { craft::Knobs k; k.lead=4; auto c=craft::build(v,40,k); OK(eq(keeps(c.plan)[0].first,16)); }                   // more build-up
 { craft::Knobs k; k.start=1; auto c=craft::build(v,40,k); OK(eq(total(c.plan),6)&&eq(keeps(c.plan)[0].first,19)); k.lead=1; k.start=2; OK(eq(keeps(craft::build(v,40,k).plan)[0].first,19)); }                  // start at the second kill
 { craft::Knobs k; k.pick={2}; auto c=craft::build(v,40,k); OK(eq(total(c.plan),6)&&keeps(c.plan).back().second>=25-1e-6); }   // only the last kill, widened to 6 s
 { craft::Knobs k; k.whole=true; auto c=craft::build(v,40,k); OK(eq(total(c.plan),40)); }
 { craft::Knobs k; k.length=10; k.lead=3; std::vector<craft::Moment> w={{5,"kill","",true},{12,"kill","",true},{19,"kill","",true}}; auto c=craft::build(w,30,k); OK(total(c.plan)<=10.2); OK(keeps(c.plan).back().second>=19); }
 { std::vector<craft::Moment> w={{5,"kill","",true},{12,"kill","",true}}; auto c=craft::build(w,30,{}); OK(keeps(c.plan).size()==2); craft::Knobs k; k.gaps=false; OK(keeps(craft::build(w,30,k).plan).size()==1); }   // dead time between kills is cut
 { std::vector<craft::Moment> w={{10,"kill","",true},{10.8,"death","",true}}; auto c=craft::build(w,30,{}); OK(keeps(c.plan).back().second<10.8); craft::Knobs k; k.death=true; OK(keeps(craft::build(w,30,k).plan).back().second>11.5); }
 { auto c=craft::build({},30,{}); OK(eq(total(c.plan),12)); auto d=craft::build({},8,{}); OK(eq(total(d.plan),8)); }   // nothing found
 { craft::Knobs k; OK(craft::read(craft::show(k),k)); craft::Knobs j=k; OK(craft::read("{\"slow_mo\":\"none\",\"longest\":\"15\",\"moments\":[1,2],\"title\":\"CLEAN\",\"tone\":\"film\"}",j)); OK(j.slow==0&&j.length==15&&j.pick.size()==2&&j.hook=="CLEAN"&&j.extra.find("film")!=std::string::npos); OK(craft::show(j)!=craft::show(k)); OK(!craft::read("nope",j)&&j.slow==0); }
 { ask::J j; OK(ask::parse(craft::schema(),j)); }
 { craft::Knobs k; k.hook="7 KILL STREAK"; k.pick={1,2}; auto c=craft::build(v,40,k); OK(c.plan.find("\"2 KILL STREAK\"")!=std::string::npos); k.pick={2}; OK(craft::build(v,40,k).plan.find("KILL STREAK")==std::string::npos); }
 { craft::Knobs was; was.slow=0; craft::Knobs k=was; k.slow=2; k.zoom=2; craft::keepUnasked(L"zoom in on every kill",was,k); OK(k.slow==0&&k.zoom==2); k.slow=2; craft::keepUnasked(L"make it hype",was,k); OK(k.slow==2); k=was; k.lead=4; k.slow=1; craft::keepUnasked(L"more build up",was,k); OK(k.lead==4&&k.slow==0); }
 { std::vector<craft::Moment> w; for(double t:{20.,23.,90.,140.,143.,146.,250.,253.}) w.push_back({t,"kill","",true}); auto c=craft::build(w,300,{}); auto k=keeps(c.plan); OK(k.size()==3); OK(k[0].first<20&&k.back().second>253); OK(c.said.find(L"7 kills")!=std::wstring::npos); craft::Knobs q; q.length=15; auto d=craft::build(w,300,q); OK(total(d.plan)<=15.5&&keeps(d.plan)[0].first>130); Project p=one(300); OK(ask::plan(p,c.plan,300).ok); }   // a long clip: a montage of the runs, the lone kill at 90 s left out
 printf("%d checks, %d bad\n",n,bad); return bad?1:0; }
