"""Protocol vectors exercise the shipped C receivers and Python monitor, no hardware."""
from pathlib import Path
import importlib.util
import struct
import subprocess
import sys
import tempfile
import shutil
import unittest

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('monitor',ROOT/'PC_UART_Monitor/g356_uart_monitor.py')
monitor=importlib.util.module_from_spec(spec);sys.modules[spec.name]=monitor;spec.loader.exec_module(monitor)
def frame(mask,kind=0x84,time=False):
    fields=[struct.pack('<hhh',2048,-2048,0),struct.pack('<hhh',82,-82,0),
            struct.pack('<fff',10,20,30),struct.pack('<h',2500),struct.pack('<fff',1,2,3),
            struct.pack('<fff',4,5,6),struct.pack('<ffff',1,0,0,0)]
    payload=b''.join(x for i,x in enumerate(fields) if mask & 1<<i)
    if time:
        body=bytes([8,len(payload)+24,2,5])+struct.pack('<IIQB',7,0xfffffffe,2**40+99,mask)+payload
        return b'\xaa\x55'+body+struct.pack('<H',monitor.crc16(body))+b'\x5a'
    body=bytes([kind,len(payload)+4])+payload
    return b'\xaa\x55'+body+bytes([sum(body)&255,0x5a])

class Receivers(unittest.TestCase):
    def test_formats_and_corruption(self):
        vectors=[frame(0x3f,2),frame(0x7f,3),frame(0x4f,4),frame(0x40,5)]
        vectors += [frame(mask,0x80|mask) for mask in range(1,128)]
        vectors += [frame(mask,time=True) for mask in (0x4f,0x7f,0x40)]
        parser=monitor.G356FrameParser()
        for f in vectors:
            self.assertTrue(monitor.validate_frame(f))
            d=monitor.parse_frame(f)
            self.assertEqual(d.valid_fields,f[22] if f[2]==8 else monitor.field_mask_and_size(f[2],f[3])[0])
            if f[2]==8:self.assertEqual((d.time_epoch,d.sample_sequence,d.sample_time_us),(7,0xfffffffe,2**40+99))
            if d.euler:self.assertEqual(d.euler,(20,10,30) if f[2]==2 else (10,20,30))
            results=[parser.feed(b) for b in f]
            self.assertEqual(results[-1],f)
            for index in (3,len(f)-2,len(f)-1):
                corrupt=bytearray(f);corrupt[index]^=1
                self.assertFalse(monitor.validate_frame(corrupt))
        self._compile_c(vectors)

    def _compile_c(self,vectors):
        arrays='\n'.join('static const unsigned char f%d[]={%s};'%(i,','.join(map(str,f))) for i,f in enumerate(vectors))
        checks='\n'.join('check(f%d,sizeof(f%d));'%(i,i) for i in range(len(vectors)))
        base='''#include <assert.h>
#include <string.h>
#include "g356.h"
#include "g356_spi.h"
int G356_PortUartReadByte(uint8_t *p){(void)p;return 0;}
int G356_PortUartWrite(const uint8_t *p,uint16_t n){(void)p;(void)n;return 0;}
void G356_PortDelayMs(uint32_t n){(void)n;}
static uint16_t sequence; static int reply_status;
static int spi_transfer(void *context,const uint8_t *tx,uint8_t *rx,uint16_t n){
 (void)context;memset(rx,0,n);
 if(n!=256){assert(G356_WireCRC(tx,n-2)==G356_WireLE(tx+n-2,2));if(tx[6]!=2)sequence=(uint16_t)G356_WireLE(tx+7,2);return 0;}
 memcpy(rx,"JYRP\\x01",5);rx[5]=(uint8_t)reply_status;rx[6]=(uint8_t)sequence;rx[7]=(uint8_t)(sequence>>8);
 uint16_t crc=G356_WireCRC(rx,10);rx[10]=(uint8_t)crc;rx[11]=(uint8_t)(crc>>8);return 0;
}
static void spi_delay(void *context,uint32_t ms){(void)context;assert(ms==10);}
static void check(const uint8_t *f, uint16_t n){
 G356_Handle_t h; uint8_t bad[92]; G356_Init(&h);
 assert(G356_ValidateFrameSized(f,n)); assert(!G356_ValidateFrameSized(f,n-1));
 for(uint16_t i=0;i<n;i++) { G356_Result_t r=G356_FeedByte(&h,f[i]); assert(r==(i==n-1?G356_RESULT_OK:G356_RESULT_NONE)); }
 if(f[2]==8){assert(h.data.has_sample_time);assert(h.data.sample_time_us==1099511627875ULL);assert(h.data.time_epoch==7);}
 if(h.data.valid_fields & 4){assert(h.data.roll==(f[2]==2?20:10));assert(h.data.pitch==(f[2]==2?10:20));}
 memcpy(bad,f,n);bad[n-2]^=1;assert(!G356_ValidateFrameSized(bad,n));
}
'''+arrays+'\nint main(void){'+checks+'''
 uint8_t out[39],p[12]={0}; assert(G356_BuildVariableCommand(0x49,p,12,out,39)==19);
 assert(G356_WireCRC(out+2,14)==G356_WireLE(out+16,2));
 assert(G356_BuildVariableCommand(0x49,p,12,out,18)==0);return 0;}
'''
        # Add SDK SPI cases to main, leaving callback and helper returns untouched.
        end=base.rfind('return 0;}')
        base=base[:end]+'''G356_SPIClient client={0,spi_transfer,spi_delay,0};uint16_t response_size;
 assert(G356_SPIExchange(&client,0,0,0,0,0,&response_size)==0);assert(response_size==0);
 reply_status=4;assert(G356_SPIExchange(&client,1,out,7,0,0,&response_size)==-4);
 reply_status=1;assert(G356_SPIExchange(&client,0,0,0,0,0,&response_size)==-2);
 '''+base[end:]
        with tempfile.TemporaryDirectory(prefix='g356-public-') as tmp:
            tmp=Path(tmp);(tmp/'test.c').write_text(base)
            command=['gcc','-std=c99','-Wall','-Wextra','-Werror','-I',str(ROOT/'G356_SDK'),str(tmp/'test.c'),str(ROOT/'G356_SDK/g356.c'),'-o',str(tmp/'test.exe')]
            subprocess.run(command,check=True,capture_output=True);subprocess.run([str(tmp/'test.exe')],check=True)
            spi_sdk=tmp/'spi_sdk';shutil.copytree(ROOT/'G356_SDK',spi_sdk)
            config=spi_sdk/'g356_config.h'
            config.write_text(config.read_text().replace('#define G356_USE_UART                 1','#define G356_USE_UART                 0').replace('#define G356_USE_SPI                  0','#define G356_USE_SPI                  1').replace('#define G356_ENABLE_DOWNLINK          1','#define G356_ENABLE_DOWNLINK          0'))
            spi_test='''#include <assert.h>
#include "g356.h"
'''+ '\n'.join(line for line in arrays.splitlines() if any(line.startswith('static const unsigned char f'+str(i)+'[]') for i in (2,131,132,133)))+'''
static const uint8_t *incoming;
int G356_PortSpiReadFrame(uint8_t *rx,uint16_t n){memcpy(rx,incoming,n);return 0;}
int main(void){G356_Handle_t h;G356_Init(&h);
 incoming=f2;assert(G356_Update(&h)==G356_RESULT_OK);
 incoming=f131;assert(G356_Update(&h)==G356_RESULT_BAD_FRAME);
 G356_SetExpectedTelemetryFormat(&h,G356_TELEMETRY_COMMON_TIME_68);
 assert(G356_Update(&h)==G356_RESULT_OK);assert(h.data.has_sample_time);
 incoming=f132;G356_SetExpectedTelemetryFormat(&h,G356_TELEMETRY_FULL_TIME_92);
 assert(G356_Update(&h)==G356_RESULT_OK);assert(h.data.valid_fields==0x7f);
 incoming=f133;G356_SetExpectedTelemetryFormat(&h,G356_TELEMETRY_QUAT_TIME_42);
 assert(G356_Update(&h)==G356_RESULT_OK);assert(h.data.valid_fields==0x40);
 assert(G356_Update(0)==G356_RESULT_PORT_ERROR);return 0;}
'''
            (tmp/'spi_mode.c').write_text(spi_test)
            subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-I',str(spi_sdk),str(tmp/'spi_mode.c'),str(spi_sdk/'g356.c'),'-o',str(tmp/'spi_mode.exe')],check=True)
            subprocess.run([str(tmp/'spi_mode.exe')],check=True)
            # Compile and run every UART platform decoder with a minimal vendor type shim.
            for source in ROOT.rglob('g356_driver.c'):
                if '/UART/' not in source.as_posix() and 'STM32F407VET6/SPI/Standard' not in source.as_posix():continue
                header=next(source.parents[0].glob('g356_driver.h'),None)
                if header is None:header=source.parent.parent/'Inc/g356_driver.h'
                (tmp/'stm32f10x.h').write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;')
                (tmp/'stm32f4xx.h').write_text('#include <stdint.h>')
                test='''#include <assert.h>
#include "g356_driver.h"
static void check(const uint8_t *f,uint16_t n){uint8_t out[G356_MAX_FRAME_SIZE];G356_Data_t d;
 for(uint16_t i=0;i<n;i++){assert(G356_FeedByte(f[i],out)==(i==n-1?G356_FRAME_VALID:G356_FRAME_PENDING));}
 G356_ParseData(out,&d);if(f[2]==8)assert(d.sample_time_us==1099511627875ULL);
 if(d.valid_fields&4)assert(d.roll==(f[2]==2?20:10));}
'''+arrays+'\nint main(void){'+checks+'return 0;}'
                (tmp/'platform.c').write_text(test)
                subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-I',str(tmp),'-I',str(header.parent),str(tmp/'platform.c'),str(source),'-o',str(tmp/'platform.exe')],check=True,capture_output=True)
                subprocess.run([str(tmp/'platform.exe')],check=True)

    def test_spi_client_sequence_and_crc(self):
        spec=importlib.util.spec_from_file_location('spi',ROOT/'SPI_Command/spi_app_client.py')
        spi=importlib.util.module_from_spec(spec);spec.loader.exec_module(spi)
        self.assertEqual(spi.crc16(b'123456789'),0x31c3)
        last=[None];executions=[]
        def transfer(data):
            if data[:5]==b'JYSPI':
                self.assertEqual(spi.crc16(data[:-2]),struct.unpack('<H',data[-2:])[0])
                if data[6]!=2:last[0]=data;executions.append(data)
                return bytes(len(data))
            request=last[0];seq=struct.unpack_from('<H',request,7)[0]
            payload=b'G356\x01\x00' if request[6]==0 else b''
            body=b'JYRP\x01'+struct.pack('<BHH',0,seq,len(payload))+payload
            return (body+struct.pack('<H',spi.crc16(body))).ljust(256,b'\x00')
        client=spi.G356SPI(transfer);client.hello();client.read_config()
        self.assertEqual(len(executions),2)

if __name__=='__main__':unittest.main()
