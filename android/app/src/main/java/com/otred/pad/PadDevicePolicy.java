package com.otred.pad;
import java.util.Locale;
/** Device identity is separate from Android's source flags: vendor firmware may label
 * fingerprint readers as gamepads. Only positively identified Sony controller nodes qualify. */
final class PadDevicePolicy {
    static boolean recognized(String raw,int vendor,int product) {
        final String name=raw==null?"":raw.trim().toLowerCase(Locale.ROOT);
        if(name.contains("goodix")||name.contains("fingerprint")||name.contains("uinput")||name.contains("gpio")||name.contains("virtual keyboard"))return false;
        return name.contains("dualsense")||name.equals("wireless controller")||name.startsWith("wireless controller ")||name.startsWith("sony ")&&name.contains("wireless controller")||
               (vendor==0x054c&&(product==0x0ce6||product==0x0df2||name.contains("controller")||name.contains("gamepad")));
    }
    static int rank(String name,int vendor,int product,boolean gamepad,boolean joystick){
        if(!gamepad||!recognized(name,vendor,product))return 0;
        return 10+(vendor==0x054c?20:0)+(product==0x0ce6||product==0x0df2?10:0)+(joystick?5:0);
    }
}