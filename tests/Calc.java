public class Calc {
 public static int arithmetic(int a,int b) { if(a<0)return a%b; return a*b-1; }
 public static int wrap(int a){return a+1;}
 public static String string(){return "quote\"\né";}

 public static int textScore(String s,int i){return s.length()+s.charAt(i)+(s.isEmpty()?1:0);}
 public static long mixed(long a,int shift,long b){return ((a+b)>>>shift)^(-b);}
 public static int compare(long a,long b){return a<b?-1:a==b?0:1;}
 public static long quotient(long a,long b){return a/b;}
 public static int narrow(int a){return (byte)a+(char)a+(short)a;}
 public static int dense(int a){
  switch(a){case -2:return 18;case -1:return 77;case 0:return -5;case 1:return 8;default:return 23;}
 }
 public static int sparse(int a){
  switch(a){case -100000:return 3;case 42:return -6;case 2000000:return 9;default:return 5;}
 }

 static class Base {
  int value;
  Base(int v){value=v;}
  int score(){return value;}
 }
 static final class Child extends Base {
  int value;
  long stamp;
  Child(int v){super(v);value=v+1;stamp=4294967296L+v;}
  int score(){return super.score()+value+(int)stamp;}
 }
 static int call(Base item){return item.score();}
 public static int model(int v){
  Base item=v<0?new Base(v):new Child(v);
  return call(item)+(item instanceof Child?((Child)item).value:0);
 }
 static class WithInit {
  static int count=42;
  WithInit(){}
 }
 public static int unsupportedInit(){return new WithInit().hashCode();}
 public static int recursive(int n){return n==0?1:n*recursive(n-1);}
}
