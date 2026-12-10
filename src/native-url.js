(function(){
 if(typeof __nativeURL!=="function")return;
 // Use the built-in UTF-8 percent encoder once per field. Serializing
 // with the upstream per-byte JS encoder stalls on the Nintendo 3DS.
 const Params=globalThis.URLSearchParams;
 const encodeFormField=value=>encodeURIComponent(value).replace(/%20|[!'()~]/g,
  ch=>ch==="%20"?"+":"%"+ch.charCodeAt(0).toString(16).toUpperCase());
 Params.prototype.toString=function(){
  const pairs=[];
  for(const [key,value] of this.entries())pairs.push(encodeFormField(key)+"="+encodeFormField(value));
  return pairs.join("&");
 };

 class NativeURL{
  constructor(input,base){this._reset(__nativeURL(String(input),base===undefined?null:String(base),null,null));}
  _reset(data){
   this._data=data;
   this._queryDirty=false;
   const params=this._params=new Params(data.search);
   for(const name of ["append","delete","set","sort"]){
    const original=params[name];
    Object.defineProperty(params,name,{value:(...args)=>{
     const result=original.apply(params,args);
     if(this._params===params)this._queryDirty=true;
     return result;
    }});
   }
  }
  _syncQuery(){
   if(!this._queryDirty)return;
   this._data=__nativeURL(this._data.href,null,"query",this._params.toString());
   this._queryDirty=false;
  }
  _set(key,value){this._reset(__nativeURL(this.href,null,key,String(value)));}
  get href(){this._syncQuery();return this._data.href;}
  set href(v){this._reset(__nativeURL(String(v),null,null,null));}
  get protocol(){return this._data.protocol;} set protocol(v){this._set("scheme",String(v).replace(/:$/,""));}
  get hostname(){return this._data.hostname;} set hostname(v){this._set("hostname",v);}
  get host(){return this._data.host;} set host(v){this._set("host",v);}
  get origin(){return this._data.origin;}
  get port(){return this._data.port;} set port(v){this._set("port",v);}
  get pathname(){return this._data.pathname;} set pathname(v){this._set("path",v);}
  get search(){this._syncQuery();return this._data.search;} set search(v){this._set("query",String(v).replace(/^\?/,""));}
  get hash(){return this._data.hash;} set hash(v){this._set("fragment",String(v).replace(/^#/,""));}
  get username(){return "";} get password(){return "";}
  get searchParams(){return this._params;}
  toString(){return this.href;} toJSON(){return this.href;}
  static canParse(input,base){try{new NativeURL(input,base);return true;}catch{return false;}}
  static parse(input,base){try{return new NativeURL(input,base);}catch{return null;}}
 }
 globalThis.URL=NativeURL;
})();
