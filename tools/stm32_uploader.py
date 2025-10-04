#!/usr/bin/env python3
"""
STM32 Bootloader Firmware Uploader
"""

import serial
import time
import sys
import os
from struct import pack, unpack

class STM32Bootloader:
    def __init__(self, port, baudrate=115200):
        try:
            print(f"Connecting to {port} at {baudrate} baud...")
            self.ser = serial.Serial(port, baudrate, timeout=5)
            self.ser.reset_input_buffer()
            self.ser.reset_output_buffer()
            time.sleep(2)
            print(f"✓ Successfully connected to {port}")
            
        except serial.SerialException as e:
            print(f"✗ Failed to open {port}: {e}")
            raise

    def wait_for_ack(self, timeout=3):
        """Wait for ACK (0x79) with timeout"""
        start_time = time.time()
        while (time.time() - start_time) < timeout:
            if self.ser.in_waiting > 0:
                response = self.ser.read(1)
                if response == b'\x79':  # ACK
                    return True
                else:
                    print(f"  Received: {response} (hex: 0x{response.hex().upper()})")
                    return False
            time.sleep(0.01)
        print("  Timeout waiting for ACK")
        return False

    def calculate_checksum(self, data):
        """Calculate XOR checksum of data"""
        checksum = 0
        for byte in data:
            checksum ^= byte
        return checksum

    def verify_firmware(self, bin_file):
        """Verify uploaded firmware using checksum"""
        print("7. Verifying firmware...")
        
        # Read original firmware file
        with open(bin_file, 'rb') as f:
            original_data = f.read()
        
        # Calculate checksum of original file
        original_checksum = self.calculate_checksum(original_data)
        print(f"   Original checksum: 0x{original_checksum:02X}")
        
        # Send verify command (6)
        print("   Sending verify command...")
        self.ser.write(bytes([0x06]))
        
        # Wait for ACK (bootloader ready for verification)
        print("   Waiting for bootloader ready...")
        if not self.wait_for_ack():
            print("✗ Bootloader not ready for verification")
            return False
        print("   ✓ Bootloader ready for verification")
        
        # Send file size for verification
        print("   Sending file size for verification...")
        size_bytes = pack('<I', len(original_data))
        self.ser.write(size_bytes)
        
        # Wait for ACK (file size acknowledged)
        print("   Waiting for file size ACK...")
        if not self.wait_for_ack():
            print("✗ File size not acknowledged for verification")
            return False
        print("   ✓ File size acknowledged")
        
        # Send original checksum
        print(f"   Sending checksum: 0x{original_checksum:02X}")
        self.ser.write(bytes([original_checksum]))
        
        # Wait for verification result ACK
        print("   Waiting for verification result...")
        if not self.wait_for_ack():
            print("✗ Checksum MISMATCH - Firmware verification failed!")
            return False
        
        print("✓ Checksum VERIFIED - Firmware is correct!")
        return True

    def upload_firmware(self, bin_file):
        """Upload firmware using clean binary protocol"""
        
        # Read firmware file
        with open(bin_file, 'rb') as f:
            firmware = f.read()
        
        file_size = len(firmware)
        print(f"Firmware size: {file_size} bytes")
        
        # Enter write flash mode
        print("1. Sending write command (3)...")
        self.ser.write(bytes([0x03]))
        
        # Wait for bootloader to be ready (ACK)
        print("2. Waiting for bootloader ready...")
        if not self.wait_for_ack():
            print("✗ Bootloader not ready for upload")
            return False
        print("   ✓ Bootloader ready")
        
        # Send file size
        print("3. Sending file size...")
        size_bytes = pack('<I', file_size)
        self.ser.write(size_bytes)
        
        # Wait for ACK for file size
        print("4. Waiting for file size ACK...")
        if not self.wait_for_ack():
            print("✗ File size not acknowledged")
            return False
        print("   ✓ File size acknowledged")
        
        # Send firmware in chunks
        print("5. Uploading firmware...")
        chunk_size = 256
        total_chunks = (file_size + chunk_size - 1) // chunk_size
        
        for chunk_num in range(total_chunks):
            start = chunk_num * chunk_size
            end = min(start + chunk_size, file_size)
            chunk_data = firmware[start:end]
            
            # Send chunk
            self.ser.write(chunk_data)
            
            # Wait for ACK for this chunk
            if not self.wait_for_ack():
                print(f"✗ Chunk {chunk_num + 1}/{total_chunks} failed")
                return False
            
            progress = ((chunk_num + 1) / total_chunks) * 100
            print(f"   ✓ Chunk {chunk_num + 1}/{total_chunks} ({progress:.1f}%)")
        
        # Wait for final ACK (upload complete)
        print("6. Waiting for upload completion...")
        if not self.wait_for_ack():
            print("✗ Upload not completed")
            return False
        
        print("✓ Firmware upload successful!")
        return True

    def erase_flash(self):
        """Erase application area"""
        print("Erasing flash...")
        self.ser.write(bytes([0x02]))
        time.sleep(1)
        
        # Read and display any messages from bootloader
        if self.ser.in_waiting > 0:
            response = self.ser.read(self.ser.in_waiting)
            print(f"Bootloader: {response.decode('ascii', errors='ignore')}")
        
        return True

    def jump_to_app(self):
        """Jump to application"""
        print("Jumping to application...")
        self.ser.write(bytes([0x04]))

    def close(self):
        if self.ser and self.ser.is_open:
            self.ser.close()
            print("Connection closed")

def main():
    if len(sys.argv) != 3:
        print("Usage: python stm32_uploader.py <COM_PORT> <FIRMWARE.BIN>")
        print("Example: python stm32_uploader.py COM6 test_app.bin")
        return
    
    port = sys.argv[1]
    bin_file = sys.argv[2]
    
    if not os.path.exists(bin_file):
        print(f"Error: File {bin_file} not found")
        return
    
    bl = None
    try:
        bl = STM32Bootloader(port)
        
        # Erase flash first
        if not bl.erase_flash():
            print("✗ Flash erase failed!")
            return
        
        # Upload firmware
        if bl.upload_firmware(bin_file):
            # Verify firmware
            if bl.verify_firmware(bin_file):
                print("🎉 Firmware upload and verification SUCCESSFUL!")
                
                answer = input("Jump to application? (y/n): ")
                if answer.lower() == 'y':
                    bl.jump_to_app()
            else:
                print("❌ Verification FAILED!")
        else:
            print("❌ Upload FAILED!")
        
    except Exception as e:
        print(f"❌ Error: {e}")
    finally:
        if bl:
            bl.close()

if __name__ == "__main__":
    main()