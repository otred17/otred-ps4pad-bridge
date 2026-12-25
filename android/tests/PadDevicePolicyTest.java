package com.otred.pad;
public final class PadDevicePolicyTest {
    static void require(boolean b,String description){if(!b)throw new AssertionError(description);}
    public static void main(String[] args){
        require(PadDevicePolicy.rank("uinput-goodix",0,0,true,true)==0,"Redmi false controller");
        require(PadDevicePolicy.rank("goodix fingerprint",0x054c,0x0ce6,true,true)==0,"deny false system node");
        require(PadDevicePolicy.rank("Virtual Keyboard",0,0,true,true)==0,"deny virtual keyboard");
        require(PadDevicePolicy.rank("Wireless Controller",0,0,true,false)>0,"Bluetooth name even without VID");
        require(PadDevicePolicy.rank("DualSense Wireless Controller",0x054c,0x0ce6,true,true)>0,"actual Sony");
        require(PadDevicePolicy.rank("DualSense Edge Wireless Controller",0x054c,0x0df2,true,true)>0,"Edge");
        require(PadDevicePolicy.rank("Wireless Controller",0x054c,0x0ce6,false,false)==0,"touchpad-only cannot be primary");
        require(PadDevicePolicy.rank("Generic unknown",0,0,true,true)==0,"unknown device");
        require(PadDevicePolicy.rank("Sony Interactive Entertainment Wireless Controller",0x054c,0x0ce6,true,true)>PadDevicePolicy.rank("Wireless Controller",0,0,true,false),"rank actual ID first");
        System.out.println("Controller identity regression: PASS");
    }
}