// Pre-analysis: GBA memory map, I/O register labels, ARM entry point.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.lang.*;
import ghidra.program.model.symbol.*;
import java.math.BigInteger;

public class GbaSetup extends GhidraScript {
  void blk(String name, long start, long len, boolean x, boolean vol) throws Exception {
    Memory m = currentProgram.getMemory();
    Address a = toAddr(start);
    MemoryBlock b = m.createUninitializedBlock(name, a, len, false);
    b.setRead(true); b.setWrite(true); b.setExecute(x); b.setVolatile(vol);
  }
  void copyBlk(String name, long start, long romSrc, long len) throws Exception {
    Memory m = currentProgram.getMemory();
    byte[] buf = new byte[(int)len];
    m.getBytes(toAddr(romSrc), buf);
    MemoryBlock b = m.createInitializedBlock(name, toAddr(start), new java.io.ByteArrayInputStream(buf), len, monitor, false);
    b.setRead(true); b.setWrite(true); b.setExecute(true);
  }
  void fn(long a, String name) throws Exception {
    Address x = toAddr(a & ~1L);
    if (getInstructionAt(x) == null) {
      try { currentProgram.getProgramContext().setValue(currentProgram.getRegister("TMode"), x, x, BigInteger.valueOf(a & 1)); }
      catch (Exception ex) { println("context conflict at " + x + ": " + ex.getMessage()); }
    }
    disassemble(x);
    if (getFunctionAt(x) == null) createFunction(x, name); else getFunctionAt(x).setName(name, SourceType.IMPORTED);
  }
  void io(long off, String name) throws Exception {
    createLabel(toAddr(0x04000000L + off), name, true, SourceType.IMPORTED);
  }
  public void run() throws Exception {
    MemoryBlock rom = currentProgram.getMemory().getBlock(toAddr(0x08000000L));
    rom.setName("ROM"); rom.setWrite(false); rom.setExecute(true);
    // RAM regions that crt0 fills from ROM (copy table at 0x0804f8c0) are mapped
    // with their initial contents so vtables and IWRAM code can be analysed.
    copyBlk("EWRAM_data", 0x02000000L, 0x083dc874L, 0x6124);
    blk("EWRAM", 0x02006124L, 0x40000 - 0x6124, true, false);
    blk("IWRAM_lo", 0x03000000L, 0x1fa4, true, false);
    copyBlk("IWRAM_code", 0x03001fa4L, 0x083e2998L, 0x2ea0 - 0x1fa4);
    blk("IWRAM_hi", 0x03002ea0L, 0x8000 - 0x2ea0, true, false);
    blk("IO",    0x04000000L, 0x400, false, true);
    blk("PALRAM",0x05000000L, 0x400, false, false);
    blk("VRAM",  0x06000000L, 0x18000, false, false);
    blk("OAM",   0x07000000L, 0x400, false, false);
    blk("SRAM",  0x0E000000L, 0x10000, false, true);
    String[][] regs = {
      {"0","REG_DISPCNT"},{"4","REG_DISPSTAT"},{"6","REG_VCOUNT"},
      {"8","REG_BG0CNT"},{"a","REG_BG1CNT"},{"c","REG_BG2CNT"},{"e","REG_BG3CNT"},
      {"10","REG_BG0HOFS"},{"12","REG_BG0VOFS"},{"14","REG_BG1HOFS"},{"16","REG_BG1VOFS"},
      {"18","REG_BG2HOFS"},{"1a","REG_BG2VOFS"},{"1c","REG_BG3HOFS"},{"1e","REG_BG3VOFS"},
      {"20","REG_BG2PA"},{"28","REG_BG2X"},{"2c","REG_BG2Y"},{"30","REG_BG3PA"},{"38","REG_BG3X"},{"3c","REG_BG3Y"},
      {"40","REG_WIN0H"},{"42","REG_WIN1H"},{"44","REG_WIN0V"},{"46","REG_WIN1V"},{"48","REG_WININ"},{"4a","REG_WINOUT"},
      {"4c","REG_MOSAIC"},{"50","REG_BLDCNT"},{"52","REG_BLDALPHA"},{"54","REG_BLDY"},
      {"60","REG_SOUND1CNT_L"},{"62","REG_SOUND1CNT_H"},{"64","REG_SOUND1CNT_X"},{"68","REG_SOUND2CNT_L"},{"6c","REG_SOUND2CNT_H"},
      {"70","REG_SOUND3CNT_L"},{"72","REG_SOUND3CNT_H"},{"74","REG_SOUND3CNT_X"},{"78","REG_SOUND4CNT_L"},{"7c","REG_SOUND4CNT_H"},
      {"80","REG_SOUNDCNT_L"},{"82","REG_SOUNDCNT_H"},{"84","REG_SOUNDCNT_X"},{"88","REG_SOUNDBIAS"},{"90","REG_WAVE_RAM"},
      {"a0","REG_FIFO_A"},{"a4","REG_FIFO_B"},
      {"b0","REG_DMA0SAD"},{"b4","REG_DMA0DAD"},{"b8","REG_DMA0CNT"},{"bc","REG_DMA1SAD"},{"c0","REG_DMA1DAD"},{"c4","REG_DMA1CNT"},
      {"c8","REG_DMA2SAD"},{"cc","REG_DMA2DAD"},{"d0","REG_DMA2CNT"},{"d4","REG_DMA3SAD"},{"d8","REG_DMA3DAD"},{"dc","REG_DMA3CNT"},
      {"100","REG_TM0CNT_L"},{"102","REG_TM0CNT_H"},{"104","REG_TM1CNT_L"},{"106","REG_TM1CNT_H"},
      {"108","REG_TM2CNT_L"},{"10a","REG_TM2CNT_H"},{"10c","REG_TM3CNT_L"},{"10e","REG_TM3CNT_H"},
      {"120","REG_SIODATA32"},{"128","REG_SIOCNT"},{"12a","REG_SIODATA8"},{"130","REG_KEYINPUT"},{"132","REG_KEYCNT"},{"134","REG_RCNT"},
      {"200","REG_IE"},{"202","REG_IF"},{"204","REG_WAITCNT"},{"208","REG_IME"},{"300","REG_POSTFLG"},{"301","REG_HALTCNT"}};
    for (String[] r : regs) io(Long.parseLong(r[0],16), r[1]);
    createLabel(toAddr(0x03007FFCL), "INTR_VECTOR_BUF", true, SourceType.IMPORTED);
    createLabel(toAddr(0x0E000000L), "SRAM_BASE", true, SourceType.IMPORTED);
    // Entry: ARM mode
    Register tm = currentProgram.getRegister("TMode");
    Address e = toAddr(0x08000000L);
    currentProgram.getProgramContext().setValue(tm, e, e, BigInteger.ZERO);
    createLabel(e, "rom_header_entry", true, SourceType.IMPORTED);
    currentProgram.getSymbolTable().addExternalEntryPoint(e);
    disassemble(e);
    createLabel(toAddr(0x080000C8L), "_start", true, SourceType.IMPORTED);
    disassemble(toAddr(0x080000C8L));
    createFunction(toAddr(0x080000C8L), "_start");
    fn(0x03002898L, "IrqHandler");          // stored to 0x03007FFC by crt0 (ARM)
    fn(0x03002558L, "iwram_03002558");      // ARM veneer target at 0x0800010c
    fn(0x0801b559L, "AgbMain");
    fn(0x0804f871L, "CopyInitSections");
    fn(0x0804f899L, "__do_global_ctors");
    // static constructor list used by __do_global_ctors
    int n = 0;
    for (long p = 0x083dc820L; p < 0x083dc868L; p += 4) {
      long t = currentProgram.getMemory().getInt(toAddr(p)) & 0xffffffffL;
      fn(t, String.format("__static_ctor_%02d", n++));
    }
    println("GBA setup done");
  }
}
