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

 static class InitBase {
  static int base;
  static { base=9; }
 }
 static class InitChild extends InitBase {
  static int count;
  static { count=base+2; }
  static int next(){return ++count;}
 }
 public static int staticInit(){return InitChild.next()*100+InitChild.next();}
 public static int arrayRoundTrip(int n){
  int[] a=new int[n];a[0]=42;return a[0]+a.length;
 }
 static int readArray(int[] a){return a[1];}
 public static int arrayCall(int n){int[] a=new int[n];a[1]=7;return readArray(a);}
 public static int stringArray(int i){String[] a={"one","two","three"};return a[i].length();}
 public static int arrayCast(){Object a=new String[]{"x"};return a instanceof Object[]?((Object[])a).length:0;}
 public static class Source {
  int state;
  public int pure(){return 123;}
  public int readState(){return state;}
 }
 public static final class ConcreteSource extends Source {}

 public static int caughtDivision(int x){try{return 24/x;}catch(ArithmeticException e){return 71;}}
 public static int caughtLong(long x){try{return (int)(24L/x);}catch(RuntimeException e){return 72;}}
 public static int finallyDivision(int x){int n=0;try{n=18/x;}catch(ArithmeticException e){n=4;}finally{n+=3;}return n;}
 public static int nestedCatch(int x){try{try{return 6/x;}catch(IllegalArgumentException e){return 19;}}catch(RuntimeException e){return 23;}}
 public static float floatMath(float a,float b){return ((a+b)*b-a)/b%3.0f;}
 public static float floatAdd(float a,float b){return a+b;}
 public static int stringHash(String s){return s.hashCode();}
 public static boolean stringEquals(String a,Object b){return a.equals(b);}
}
