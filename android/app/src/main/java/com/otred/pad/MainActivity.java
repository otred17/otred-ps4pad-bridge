package com.otred.pad;

import android.app.*;
import android.os.*;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.hardware.input.InputManager;
import android.view.*;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import android.text.InputType;

public class MainActivity extends Activity implements InputManager.InputDeviceListener {
    private static final int BG=0xff080e17,CARD=0xff15202c,LINE=0xff293a48,WHITE=0xfff0f5fa,MUTED=0xff91a5b5,GREEN=0xff42e6b4;
    private LinearLayout home;private FrameLayout root;private TextView device,status,count;private EditText ip;
    private Button connect,eco;private View blackout;
    private InputManager inputs;private int controller=-1,keys,hat,lx=128,ly=128,rx=128,ry=128,l2,r2;
    private Opad.Session session;private boolean active,dim;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private final Runnable refresh=new Runnable(){public void run(){
        if(count!=null&&session!=null&&!dim){count.setText("حزم مرسلة  •  "+session.sent);if(session.ready)status.setText("● الإرسال نشط إلى السوني");}
        handler.postDelayed(this,1000);
    }};
    @Override public void onCreate(Bundle b){
        super.onCreate(b);getWindow().setStatusBarColor(BG);getWindow().setNavigationBarColor(BG);
        build();inputs=(InputManager)getSystemService(INPUT_SERVICE);inputs.registerInputDeviceListener(this,handler);scan();handler.post(refresh);
    }
    private int dp(float n){return Math.round(n*getResources().getDisplayMetrics().density);}
    private GradientDrawable shape(int color,int border,int radius){
        GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));if(border!=0)d.setStroke(dp(1),border);return d;
    }
    private TextView text(String s,int sp,int c,boolean bold){
        TextView v=new TextView(this);v.setText(s);v.setTextSize(sp);v.setTextColor(c);v.setGravity(Gravity.RIGHT);if(bold)v.setTypeface(null,Typeface.BOLD);return v;
    }
    private LinearLayout column(){LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);return l;}
    private void add(LinearLayout p,View v,int h,int top){LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(-1,h<0?h:dp(h));lp.topMargin=dp(top);p.addView(v,lp);}
    private LinearLayout card(){LinearLayout l=column();l.setBackground(shape(CARD,LINE,23));l.setPadding(dp(20),dp(17),dp(20),dp(17));return l;}
    private Button button(String s,boolean primary){
        Button b=new Button(this);b.setText(s);b.setAllCaps(false);b.setTextSize(16);b.setTypeface(null,Typeface.BOLD);b.setTextColor(primary?BG:WHITE);
        b.setBackground(shape(primary?GREEN:0xff203142,primary?0:LINE,16));return b;
    }
    private void build(){
        root=new FrameLayout(this);root.setBackgroundColor(BG);root.setLayoutDirection(View.LAYOUT_DIRECTION_RTL);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setVerticalScrollBarEnabled(false);
        home=column();home.setPadding(dp(22),dp(24),dp(22),dp(28));scroll.addView(home);root.addView(scroll);
        TextView brand=text("OTRED  /  PAD",13,GREEN,true);brand.setGravity(Gravity.RIGHT);brand.setLetterSpacing(.14f);add(home,brand,-2,0);
        add(home,text("يدك، على السوني.",32,WHITE,true),-2,12);
        add(home,text("جسر تحكم محلي  •  DualSense → PS4",14,MUTED,false),-2,8);
        LinearLayout c=card();add(home,c,-2,26);add(c,text("01     يد التحكم",14,GREEN,true),-2,0);
        device=text("جاري البحث عن اليد…",18,WHITE,true);add(c,device,-2,12);
        add(c,text("اقرن DualSense من إعدادات البلوتوث أولاً.",13,MUTED,false),-2,8);
        Button bluetooth=button("إعدادات البلوتوث",false);bluetooth.setOnClickListener(v->startActivity(new Intent(android.provider.Settings.ACTION_BLUETOOTH_SETTINGS)));add(c,bluetooth,46,13);
        LinearLayout net=card();add(home,net,-2,15);add(net,text("02     اتصال بلايستيشن",14,GREEN,true),-2,0);
        add(net,text("عنوان IP للجهاز",15,WHITE,true),-2,12);
        ip=new EditText(this);ip.setSingleLine(true);ip.setTextColor(WHITE);ip.setHintTextColor(MUTED);ip.setTextSize(20);
        ip.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_URI);ip.setHint("192.168.1.100");ip.setText(getPreferences(0).getString("ip",""));ip.setGravity(Gravity.CENTER);ip.setLayoutDirection(View.LAYOUT_DIRECTION_LTR);
        ip.setBackground(shape(BG,LINE,14));ip.setPadding(dp(14),0,dp(14),0);add(net,ip,55,9);
        add(net,text("UDP  4265  •  OPAD v1",12,MUTED,false),-2,8);
        connect=button("اتصال",true);connect.setOnClickListener(v->{if(session!=null)stop("تم إيقاف الإرسال");else start();});add(net,connect,55,15);
        status=text("○  غير متصل",15,MUTED,true);add(net,status,-2,12);count=text("حزم مرسلة  •  0",12,MUTED,false);add(net,count,-2,5);
        add(net,text("حالة الإرسال لا تعني أن السوني استقبل؛ اختبر الحركة على التلفزيون.",12,MUTED,false),-2,9);
        LinearLayout saving=card();add(home,saving,-2,15);add(saving,text("03     وضع اللعب",14,GREEN,true),-2,0);
        add(saving,text("وفّر الطاقة واستخدم اليد للسوني فقط",18,WHITE,true),-2,12);
        add(saving,text("شاشة سوداء بأقل سطوع، دون رسوم متحركة. تبقى الشاشة مفتوحة لقراءة اليد؛ قفل الهاتف فعلياً يوقف النقل.",13,MUTED,false),-2,9);
        eco=button("تفعيل الشاشة السوداء",false);eco.setEnabled(false);eco.setOnClickListener(v->dim(true));add(saving,eco,52,15);
        add(home,text("محلي بالكامل  •  بدون حساب أو إعلانات",12,MUTED,false),-2,22);
        blackout=new FrameLayout(this);blackout.setBackgroundColor(0xff000000);blackout.setVisibility(View.GONE);blackout.setClickable(true);
        blackout.setOnClickListener(v->dim(false));root.addView(blackout,new FrameLayout.LayoutParams(-1,-1));setContentView(root);
    }
    private static boolean gamepad(InputDevice d){return d!=null&&!d.isVirtual()&&((d.getSources()&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD||(d.getSources()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK);}
    private void scan(){
        int old=controller,found=-1;InputDevice chosen=null;
        if(gamepad(InputDevice.getDevice(old))){found=old;chosen=InputDevice.getDevice(old);}
        else for(int id:InputDevice.getDeviceIds()){InputDevice d=InputDevice.getDevice(id);if(gamepad(d)){if(chosen==null||d.getVendorId()==0x054c){found=id;chosen=d;}if(d.getVendorId()==0x054c)break;}}
        controller=found;device.setText(chosen==null?"لم يتم العثور على يد":"●  "+chosen.getName());device.setTextColor(chosen==null?MUTED:GREEN);
        if(old!=controller&&session!=null)stop("تغير اتصال اليد، أعد الاتصال");
        if(session==null)connect.setEnabled(controller>=0);
    }
    public void onInputDeviceAdded(int id){scan();}public void onInputDeviceChanged(int id){scan();}public void onInputDeviceRemoved(int id){scan();}
    private void start(){
        scan();if(controller<0){status.setText("اقرن يد التحكم أولاً");return;}
        java.net.InetAddress target;try{target=Opad.address(ip.getText().toString());}catch(Exception e){ip.setError("أدخل عنوان IPv4 محلي صحيح");return;}
        getPreferences(0).edit().putString("ip",target.getHostAddress()).apply();
        ((InputMethodManager)getSystemService(INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(ip.getWindowToken(),0);ip.clearFocus();
        reset();active=true;connect.setText("قطع الاتصال");ip.setEnabled(false);eco.setEnabled(true);status.setText("●  بدء الإرسال…");status.setTextColor(GREEN);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        session=new Opad.Session(target,Opad.PORT,error->handler.post(()->{
            session=null;active=false;connect.setText("اتصال");connect.setEnabled(controller>=0);ip.setEnabled(true);eco.setEnabled(false);
            if(error!=null)status.setText("تعذر الإرسال: "+error);status.setTextColor(MUTED);
            getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);dim(false);
        }));
        new Thread(session,"opad-sender").start();
    }
    private void reset(){keys=hat=l2=r2=0;lx=ly=rx=ry=128;}
    private void stop(String reason){
        if(session==null)return;active=false;reset();session.close();connect.setEnabled(false);eco.setEnabled(false);
        status.setText(reason);status.setTextColor(MUTED);dim(false);getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }
    private void dim(boolean value){
        dim=value&&active;blackout.setVisibility(dim?View.VISIBLE:View.GONE);
        WindowManager.LayoutParams a=getWindow().getAttributes();a.screenBrightness=dim?.01f:-1f;getWindow().setAttributes(a);
        getWindow().getDecorView().setSystemUiVisibility(dim?(View.SYSTEM_UI_FLAG_FULLSCREEN|View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY):0);
        if(dim){blackout.setContentDescription("الشاشة السوداء نشطة. المس الشاشة للرجوع");blackout.requestFocus();}
    }
    @Override protected void onPause(){stop("توقف الإرسال لأن التطبيق لم يعد في الواجهة");super.onPause();}
    @Override public void onWindowFocusChanged(boolean has){super.onWindowFocusChanged(has);if(!has&&active)stop("توقف الإرسال لفقدان تركيز التطبيق");}
    @Override protected void onDestroy(){handler.removeCallbacks(refresh);if(inputs!=null)inputs.unregisterInputDeviceListener(this);stop("تم الإيقاف");super.onDestroy();}
    private int mask(int code){switch(code){
        case KeyEvent.KEYCODE_BUTTON_A:return Opad.CROSS;case KeyEvent.KEYCODE_BUTTON_B:return Opad.CIRCLE;
        case KeyEvent.KEYCODE_BUTTON_X:return Opad.SQUARE;case KeyEvent.KEYCODE_BUTTON_Y:return Opad.TRIANGLE;
        case KeyEvent.KEYCODE_BUTTON_L1:return Opad.L1;case KeyEvent.KEYCODE_BUTTON_R1:return Opad.R1;
        case KeyEvent.KEYCODE_BUTTON_L2:return Opad.L2;case KeyEvent.KEYCODE_BUTTON_R2:return Opad.R2;
        case KeyEvent.KEYCODE_BUTTON_THUMBL:return Opad.L3;case KeyEvent.KEYCODE_BUTTON_THUMBR:return Opad.R3;
        case KeyEvent.KEYCODE_BUTTON_SELECT:return Opad.SELECT;case KeyEvent.KEYCODE_BUTTON_START:return Opad.START;
        case KeyEvent.KEYCODE_BUTTON_MODE:return Opad.PS;
        case KeyEvent.KEYCODE_DPAD_UP:return Opad.UP;case KeyEvent.KEYCODE_DPAD_DOWN:return Opad.DOWN;
        case KeyEvent.KEYCODE_DPAD_LEFT:return Opad.LEFT;case KeyEvent.KEYCODE_DPAD_RIGHT:return Opad.RIGHT;
        case KeyEvent.KEYCODE_BUTTON_1:return Opad.TOUCH;default:return 0;
    }}
    private void send(){if(active&&session!=null){
        InputDevice d=InputDevice.getDevice(controller);int b=keys|hat;
        boolean analogL=hasAxis(d,MotionEvent.AXIS_LTRIGGER)||hasAxis(d,MotionEvent.AXIS_BRAKE),analogR=hasAxis(d,MotionEvent.AXIS_RTRIGGER)||hasAxis(d,MotionEvent.AXIS_GAS);
        int a=analogL?l2:Math.max(l2,(keys&Opad.L2)!=0?255:0),c=analogR?r2:Math.max(r2,(keys&Opad.R2)!=0?255:0);
        if(a>25)b|=Opad.L2;if(c>25)b|=Opad.R2;session.submit(new Opad.State(b,lx,ly,rx,ry,a,c));
    }}
    @Override public boolean dispatchKeyEvent(KeyEvent e){
        if(active&&e.getDeviceId()==controller){
            int m=mask(e.getKeyCode());if(m!=0){
                if(e.getAction()==KeyEvent.ACTION_DOWN)keys|=m;else if(e.getAction()==KeyEvent.ACTION_UP)keys&=~m;send();
            }
            return true;
        }return super.dispatchKeyEvent(e);
    }
    private float axis(MotionEvent e,int axis){return e.getAxisValue(axis);}
    private boolean hasAxis(InputDevice d,int axis){return d!=null&&d.getMotionRange(axis,InputDevice.SOURCE_JOYSTICK)!=null;}
    private int stick(MotionEvent e,int axis){
        InputDevice.MotionRange r=e.getDevice().getMotionRange(axis,InputDevice.SOURCE_JOYSTICK);
        return r==null?128:Opad.stick(axis(e,axis),r.getFlat());
    }
    private int trigger(MotionEvent e,int primary,int fallback){
        InputDevice d=e.getDevice();int ax=hasAxis(d,primary)?primary:fallback;InputDevice.MotionRange r=d.getMotionRange(ax,InputDevice.SOURCE_JOYSTICK);
        return r==null?0:Opad.trigger(axis(e,ax),r.getMin(),r.getMax());
    }
    @Override public boolean dispatchGenericMotionEvent(MotionEvent e){
        if(active&&e.getDeviceId()==controller){
            if(e.getAction()==MotionEvent.ACTION_MOVE&&e.isFromSource(InputDevice.SOURCE_JOYSTICK)&&e.getDevice()!=null){
                lx=stick(e,MotionEvent.AXIS_X);ly=stick(e,MotionEvent.AXIS_Y);
                rx=stick(e,hasAxis(e.getDevice(),MotionEvent.AXIS_Z)?MotionEvent.AXIS_Z:MotionEvent.AXIS_RX);
                ry=stick(e,hasAxis(e.getDevice(),MotionEvent.AXIS_RZ)?MotionEvent.AXIS_RZ:MotionEvent.AXIS_RY);
                l2=trigger(e,MotionEvent.AXIS_LTRIGGER,MotionEvent.AXIS_BRAKE);r2=trigger(e,MotionEvent.AXIS_RTRIGGER,MotionEvent.AXIS_GAS);
                float x=axis(e,MotionEvent.AXIS_HAT_X),y=axis(e,MotionEvent.AXIS_HAT_Y);hat=0;
                if(x<-.5)hat|=Opad.LEFT;if(x>.5)hat|=Opad.RIGHT;if(y<-.5)hat|=Opad.UP;if(y>.5)hat|=Opad.DOWN;send();
            }return true;
        }return super.dispatchGenericMotionEvent(e);
    }
}
