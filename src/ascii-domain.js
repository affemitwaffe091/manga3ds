// Deliberately limited DNS host conversion. Non-ASCII and IDNA A-labels
// remain unsupported until a full IDNA implementation is verified on CTR.
// WHATWG URL still handles path/query parsing and relative resolution;
// the native transport independently validates every destination.
export function toASCII(domain,opts={}){
 if(typeof domain!=="string"||!domain||domain.length>254)return null;
 const result=domain.toLowerCase();
 const labels=result.endsWith(".")?result.slice(0,-1).split("."):result.split(".");
 for(const label of labels){
  if(!label||label.length>63||label.startsWith("-")||label.endsWith("-")||label.startsWith("xn--"))return null;
  for(let i=0;i<label.length;i++){
   const c=label.charCodeAt(i);
   if(!((c>=97&&c<=122)||(c>=48&&c<=57)||c===45))return null;
  }
 }
 return result;
}
