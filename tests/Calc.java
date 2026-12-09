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
}
