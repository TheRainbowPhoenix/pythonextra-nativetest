/* Test the ClassPad File_* ABI against a live ExQlem fls0 host directory. */
#include <appdef.h>
#include <sdk/os/file.h>
#include <sdk/os/debug.h>
#include <sdk/os/lcd.h>
#include <stdint.h>
APP_NAME("fls0 probe")
APP_DESCRIPTION("Check persistent file create/read/write from the mini OS.")
APP_AUTHOR("Minitron")
APP_VERSION("1.0")
static int same(const uint8_t *a,const uint8_t *b,unsigned n) {
    for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return 0;
    return 1;
}
int main(void) {
    static const char filename[]="\\fls0\\minitron-proof.txt";
    static const uint8_t payload[]="MINITRON-LIVE-FLS0-RW-OK\n";
    uint8_t check[sizeof(payload)]={0};
    int fd=File_Open(filename,FILE_OPEN_WRITE|FILE_OPEN_CREATE);
    if(fd<0) return 1;
    if(File_Write(fd,payload,sizeof(payload))!=(int)sizeof(payload)) {
        File_Close(fd);return 2;
    }
    if(File_Flush(fd)<0) {File_Close(fd);return 3;}
    if(File_Close(fd)<0) return 4;
    fd=File_Open(filename,FILE_OPEN_READ);
    if(fd<0) return 5;
    if(File_Read(fd,check,sizeof(check))!=(int)sizeof(check)) {
        File_Close(fd);return 6;
    }
    if(File_Close(fd)<0) return 7;
    if(!same(payload,check,sizeof(payload)))return 8;
    Debug_SetCursorPosition(0,0);
    Debug_PrintString("fls0 R/W PASS",0);
    LCD_Refresh();
    return 0;
}
