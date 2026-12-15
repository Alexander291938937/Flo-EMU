"""Esegue LDA #$15, ADDA #$15, STA $2100 senza firmware."""
from florenzi128 import PC128

with PC128() as pc:
    pc.load_program(bytes.fromhex("86 15 8B 15 B7 21 00"), address=0x3000)
    regs = pc.run_until(0x3007)
    print(f"PC=${regs['pc']:04X}  A={regs['a']}  RAM[$2100]={pc.peek(0x2100)}")
    assert regs["a"] == pc.peek(0x2100) == 42
