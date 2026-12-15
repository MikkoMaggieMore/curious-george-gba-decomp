// Seed Thumb/ARM functions in the code region that auto-analysis missed.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.mem.*;
import ghidra.program.model.lang.*;
import java.math.BigInteger;

public class GbaSeed extends GhidraScript {
  public void run() throws Exception {
    long[][] ranges = {{0x08000200L, 0x08070000L}, {0x03001fa4L, 0x03002ea0L}};
    Memory mem = currentProgram.getMemory();
    Listing lst = currentProgram.getListing();
    Register tm = currentProgram.getRegister("TMode");
    int made = 0;
    for (long[] rg : ranges) { long start = rg[0], end = rg[1];
    for (int pass = 0; pass < 3; pass++) {
      int madeThis = 0;
      for (long o = start; o < end; o += 2) {
        Address a = toAddr(o);
        if (lst.getInstructionContaining(a) != null) continue;
        if (lst.getDefinedDataContaining(a) != null) continue;
        int hw = mem.getShort(a) & 0xffff;
        boolean thumbPush = (hw & 0xff00) == 0xb500 || ((hw & 0xff00) == 0xb400 && (hw & 0xff)!=0); // push {..,lr} or push {r..}
        boolean armPush = (o % 4 == 0) && ((mem.getInt(a) & 0xffff4000) == 0xe92d4000);
        if (!thumbPush && !armPush) continue;
        // only accept if previous instruction ends a flow or is padding/literal
        BigInteger mode = armPush ? BigInteger.ZERO : BigInteger.ONE;
        try { currentProgram.getProgramContext().setValue(tm, a, a, mode); } catch (Exception ex) { continue; }
        DisassembleCommand cmd = new DisassembleCommand(a, null, true);
        cmd.applyTo(currentProgram, monitor);
        Instruction ins = lst.getInstructionAt(a);
        if (ins == null) continue;
        if (getFunctionAt(a) == null && getFunctionContaining(a) == null) {
          CreateFunctionCmd cf = new CreateFunctionCmd(a);
          if (cf.applyTo(currentProgram, monitor)) { made++; madeThis++; }
        }
      }
      println("pass " + pass + " created " + madeThis);
      if (madeThis == 0) break;
    }}
    // also: any BL target that is undefined code
    println("seed total " + made + " functions=" + currentProgram.getFunctionManager().getFunctionCount());
  }
}
