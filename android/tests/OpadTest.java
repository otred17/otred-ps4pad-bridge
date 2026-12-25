package com.otred.pad;
import java.net.*;
import java.util.*;
import java.util.concurrent.*;
public class OpadTest {
    static void ok(boolean test,String message){if(!test)throw new AssertionError(message);}
    public static void main(String[] args)throws Exception{
        byte[] p=new byte[20];Opad.pack(p,0x1234,new Opad.State(Opad.CROSS|Opad.UP,0,1,127,255,32,64));
        byte[] expected={79,80,65,68,1,0,0x34,0x12,0x10,0x40,0,0,0,1,127,(byte)255,32,64,0,0};
        ok(Arrays.equals(p,expected),"wire format");
        ok(Opad.stick(0,.1f)==128&&Opad.stick(-1,.1f)==0&&Opad.stick(1,.1f)==255,"stick");
        ok(Opad.trigger(.5f,0,1)==128,"trigger");ok(Opad.address("192.168.8.107").isSiteLocalAddress(),"local IPv4");
        try{Opad.address("8.8.8.8");throw new AssertionError("public IP accepted");}catch(UnknownHostException expectedError){}
        try(DatagramSocket receiver=new DatagramSocket(0,InetAddress.getLoopbackAddress())){
            receiver.setSoTimeout(1500);CountDownLatch done=new CountDownLatch(1);
            Opad.Session s=new Opad.Session(InetAddress.getLoopbackAddress(),receiver.getLocalPort(),e->{ok(e==null,"sender error");done.countDown();});
            Thread worker=new Thread(s);worker.start();DatagramPacket d=new DatagramPacket(new byte[20],20);
            receiver.receive(d);ok(d.getLength()==20&&d.getData()[4]==1&&d.getData()[12]==(byte)128,"neutral");
            s.submit(new Opad.State(Opad.CROSS|Opad.RIGHT,128,128,128,128,0,0));
            boolean hit=false;for(int i=0;i<20&&!hit;i++){receiver.receive(d);hit=(d.getData()[8]&0xff)==32&&(d.getData()[9]&0xff)==64;}
            ok(hit,"button update");s.close();ok(done.await(2,TimeUnit.SECONDS),"close");
            boolean neutral=false;for(int i=0;i<10&&!neutral;i++){receiver.receive(d);neutral=d.getData()[5]==0&&d.getData()[8]==0&&d.getData()[9]==0;}
            ok(neutral,"neutral on disconnect");
        }System.out.println("OPAD unit and live UDP loopback: PASS");
    }
}
