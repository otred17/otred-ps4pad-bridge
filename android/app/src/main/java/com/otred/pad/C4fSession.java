package com.otred.pad;

import android.annotation.SuppressLint;
import android.content.Context;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.view.View;
import android.webkit.*;
import android.widget.FrameLayout;
import java.io.*;
import java.net.InetAddress;
import java.nio.charset.StandardCharsets;

/** One hidden, local, locked-down WebView provides data-channel transport.
 * Controller input is captured natively by the Activity, not by browser Gamepad API. */
final class C4fSession {
    private final FrameLayout root;
    private final WebView web;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private final Opad.Observer observer;
    private final String origin,html;
    private boolean pageReady,stopping,finished,flushQueued;
    private Opad.State latest=Opad.NEUTRAL,previous=Opad.NEUTRAL;
    private long lastFlush;
    boolean ready;
    int sent,reports;
    String label="جاري الاتصال بمستقبل Control4Free…";
    private final Runnable flush=()->{
        flushQueued=false;if(!pageReady||stopping||finished)return;
        Opad.State s=latest;previous=s;lastFlush=SystemClock.uptimeMillis();
        eval("window.setPadState("+s.buttons+","+s.lx+","+s.ly+","+s.rx+","+s.ry+","+s.l2+","+s.r2+");");
    };
    private String asset(Context c)throws IOException {
        try(InputStream in=c.getAssets().open("c4f.js");ByteArrayOutputStream out=new ByteArrayOutputStream()){
            byte[] b=new byte[4096];int n;while((n=in.read(b))!=-1)out.write(b,0,n);
            return new String(out.toByteArray(),StandardCharsets.UTF_8);
        }
    }
    @SuppressLint("SetJavaScriptEnabled")
    C4fSession(Context context,FrameLayout root,InetAddress address,Opad.Observer observer)throws IOException {
        this.root=root;this.observer=observer;origin="http://"+address.getHostAddress()+":4264";
        html="<!doctype html><meta charset='utf-8'><meta http-equiv='Content-Security-Policy' content=\"default-src 'none'; script-src 'unsafe-inline'; connect-src 'self'\"><body style='background:#000'><script>"+asset(context)+"</script>";
        web=new WebView(context);
        web.setBackgroundColor(0xff000000);web.setFocusable(false);web.setFocusableInTouchMode(false);
        web.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
        WebSettings cfg=web.getSettings();cfg.setJavaScriptEnabled(true);cfg.setAllowFileAccess(false);cfg.setAllowContentAccess(false);
        cfg.setDomStorageEnabled(false);cfg.setSupportMultipleWindows(false);cfg.setJavaScriptCanOpenWindowsAutomatically(false);
        cfg.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        web.addJavascriptInterface(new Bridge(),"NativePad");
        web.setWebViewClient(new WebViewClient(){
            @Override public boolean shouldOverrideUrlLoading(WebView v,WebResourceRequest req){return true;}
            @Override public boolean shouldOverrideUrlLoading(WebView v,String url){return true;}
            @Override public WebResourceResponse shouldInterceptRequest(WebView v,WebResourceRequest req){
                Uri u=req.getUrl();return (origin+"/rtc").equals(u.toString())||(origin+"/").equals(u.toString())?null:
                new WebResourceResponse("text/plain","UTF-8",new ByteArrayInputStream(new byte[0]));
            }
            @Override public void onPageFinished(WebView v,String url){
                if(stopping||finished||pageReady)return;pageReady=true;
                eval("window.startPad();");handler.post(flush);
            }
            @Override public boolean onRenderProcessGone(WebView v,RenderProcessGoneDetail detail){
                handler.post(()->finish("تعطّل Android WebView"));return true;
            }
        });
    }
    void start(){root.addView(web,0,new FrameLayout.LayoutParams(1,1));web.loadDataWithBaseURL(origin+"/",html,"text/html","UTF-8",null);}
    private void eval(String js){if(!finished)web.evaluateJavascript(js,null);}
    void submit(Opad.State s){
        if(stopping||finished||s.equals(latest))return;latest=s;
        if(!pageReady)return;
        if(s.buttons!=previous.buttons){handler.removeCallbacks(flush);flush.run();return;}
        if(!flushQueued){flushQueued=true;handler.postDelayed(flush,Math.max(0,12-(SystemClock.uptimeMillis()-lastFlush)));}
    }
    void close(){
        if(stopping||finished)return;stopping=true;ready=false;handler.removeCallbacks(flush);
        if(pageReady)eval("window.stopPad();");
        handler.postDelayed(()->finish(null),350);
    }
    private void finish(String error){
        if(finished)return;finished=true;stopping=true;ready=false;handler.removeCallbacks(flush);
        root.removeView(web);web.removeJavascriptInterface("NativePad");web.stopLoading();web.destroy();observer.closed(error);
    }
    private final class Bridge {
        @JavascriptInterface public void report(String message,int count,int packets,boolean usable){
            handler.post(()->{if(finished||stopping)return;label=message;reports=Math.max(0,count);sent=Math.max(0,packets);ready=usable;});
        }
        @JavascriptInterface public void fail(String message){handler.post(()->finish(message));}
    }
}