package com.otred.pad;

import java.net.*;
import java.util.Arrays;

/** Wire format from otred_ps4pad.c. No stop flag is ever sent. */
final class Opad {
    static final int PORT=4265, MASK=0x0011ffff;
    static final int SELECT=1, L3=2, R3=4, START=8, UP=16, RIGHT=32, DOWN=64, LEFT=128,
        L2=256,R2=512,L1=1024,R1=2048,TRIANGLE=4096,CIRCLE=8192,CROSS=16384,SQUARE=32768,PS=65536,TOUCH=1048576;
    static final State NEUTRAL=new State(0,128,128,128,128,0,0);
    static final class State {
        final int buttons,lx,ly,rx,ry,l2,r2;
        State(int buttons,int lx,int ly,int rx,int ry,int l2,int r2) {
            this.buttons=buttons&MASK; this.lx=clamp(lx);this.ly=clamp(ly);
            this.rx=clamp(rx);this.ry=clamp(ry);this.l2=clamp(l2);this.r2=clamp(r2);
        }
        boolean neutral(){return buttons==0&&lx==128&&ly==128&&rx==128&&ry==128&&l2==0&&r2==0;}
        @Override public boolean equals(Object other){
            if(!(other instanceof State))return false;State s=(State)other;
            return buttons==s.buttons&&lx==s.lx&&ly==s.ly&&rx==s.rx&&ry==s.ry&&l2==s.l2&&r2==s.r2;
        }
        @Override public int hashCode(){return Arrays.hashCode(new int[]{buttons,lx,ly,rx,ry,l2,r2});}
    }
    static int clamp(int n){return Math.max(0,Math.min(255,n));}
    static int stick(float v,float flat){
        if((Float.isNaN(v)||Float.isInfinite(v))||Math.abs(v)<=Math.max(.06f,flat)) return 128;
        return clamp(Math.round(128+(v<0?128:127)*Math.max(-1f,Math.min(1f,v))));
    }
    static int trigger(float v,float min,float max){
        if((Float.isNaN(v)||Float.isInfinite(v))||max<=min)return 0;
        int n=clamp(Math.round((v-min)*255/(max-min)));return n<7?0:n;
    }
    static void pack(byte[] buf,int sequence,State state){
        buf[0]='O';buf[1]='P';buf[2]='A';buf[3]='D';buf[4]=1;buf[5]=0;
        buf[6]=(byte)sequence;buf[7]=(byte)(sequence>>>8);
        int b=state.buttons;for(int i=0;i<4;i++)buf[8+i]=(byte)(b>>>(i*8));
        buf[12]=(byte)state.lx;buf[13]=(byte)state.ly;buf[14]=(byte)state.rx;buf[15]=(byte)state.ry;
        buf[16]=(byte)state.l2;buf[17]=(byte)state.r2;buf[18]=0;buf[19]=0;
    }
    static InetAddress address(String input) throws UnknownHostException {
        String[] p=input.trim().split("\\.",-1);
        if(p.length!=4)throw new UnknownHostException("IPv4 required");
        byte[] bytes=new byte[4];for(int i=0;i<4;i++){
            if(!p[i].matches("[0-9]{1,3}"))throw new UnknownHostException("Invalid IPv4");
            int v=Integer.parseInt(p[i]);if(v>255)throw new UnknownHostException("Invalid IPv4");bytes[i]=(byte)v;
        }
        InetAddress addr=InetAddress.getByAddress(bytes);
        if(!addr.isSiteLocalAddress()&&!addr.isLoopbackAddress())throw new UnknownHostException("Local IP required");
        return addr;
    }
    interface Observer {void closed(String error);}
    static final class Session implements Runnable {
        private final InetAddress address;private final int port;private final Observer observer;
        private final Object lock=new Object();private State latest=NEUTRAL;private boolean stop;private int sequence;
        volatile long sent;volatile boolean ready;
        Session(InetAddress a,int p,Observer o){address=a;port=p;observer=o;}
        void submit(State s){synchronized(lock){if(!stop&&!latest.equals(s)){latest=s;lock.notifyAll();}}}
        void close(){synchronized(lock){stop=true;latest=NEUTRAL;lock.notifyAll();}}
        public void run(){
            String error=null;
            try(DatagramSocket socket=new DatagramSocket()){
                byte[] buf=new byte[20];DatagramPacket pkt=new DatagramPacket(buf,buf.length,address,port);
                long last=0; State previous=null;ready=true;
                try {
                    while(true){
                        State s;
                        synchronized(lock){
                            while(!stop){
                                long now=System.nanoTime()/1000000L;
                                long interval=latest.neutral()?180:16;
                                long due=last+(latest.equals(previous)?interval:4);
                                if(previous==null||now>=due)break;
                                lock.wait(Math.max(1,due-now));
                            }
                            if(stop)break;s=latest;
                        }
                        pack(buf,sequence++,s);socket.send(pkt);sent++;previous=s;last=System.nanoTime()/1000000L;
                    }
                }finally{
                    // Repeat neutral in case a datagram was dropped. Never terminate console receiver.
                    for(int i=0;i<3;i++){pack(buf,sequence++,NEUTRAL);socket.send(pkt);}
                }
            }catch(Exception e){error=e.getClass().getSimpleName();}
            finally{ready=false;observer.closed(error);}
        }
    }
}
