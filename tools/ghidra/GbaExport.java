// Export decompiled pseudo-C for every function, plus a function index and _start disassembly.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.util.*;

public class GbaExport extends GhidraScript {
  public void run() throws Exception {
    String outDir = getScriptArgs()[0];
    new File(outDir + "/src").mkdirs();
    DecompInterface di = new DecompInterface();
    DecompileOptions opt = new DecompileOptions();
    opt.grabFromProgram(currentProgram); opt.setRespectReadOnly(true);
    di.setOptions(opt);
    di.toggleCCode(true); di.toggleSyntaxTree(true);
    di.openProgram(currentProgram);
    // libgcc interworking stubs: bx r0 .. bx r11
    for (int r = 0; r < 12; r++) {
      Function cv = getFunctionAt(toAddr(0x08066CB0L + 2*r));
      if (cv != null) cv.setName("_call_via_r" + r, ghidra.program.model.symbol.SourceType.USER_DEFINED);
    }
    String[][] known = {{"0801b558","AgbMain"},{"08050fd0","HardwareInit"},{"0804f870","CopyInitSections"},{"0804f898","__do_global_ctors"},
      {"0805001c","WaitFrameStart"},{"08050038","Input_Update"},{"0805005c","Input_Reset"},{"08050080","SaveVram"},{"080500bc","RestoreVram"},
      {"080501bc","FormatCore"},{"08050bd8","MemCopy"},{"08052688","operator_new"},{"080526ac","operator_delete"},
      {"08052700","TrackAlloc"},{"0805274c","UntrackAlloc"},{"0806318c","Heap_Init"},{"08063208","Heap_Stat"},{"08063300","Heap_Alloc"},{"080633cc","Heap_Free"}};
    for (String[] k : known) { Function kf = getFunctionAt(toAddr(Long.parseLong(k[0],16))); if (kf != null) kf.setName(k[1], ghidra.program.model.symbol.SourceType.USER_DEFINED); }
    PrintWriter idx = new PrintWriter(new FileWriter(outDir + "/functions.csv"));
    idx.println("address,name,size_bytes,isa,calls_in,calls_out,decompiled_ok");
    Map<Long, PrintWriter> files = new TreeMap<>();
    FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
    int n = 0, ok = 0;
    ReferenceManager rm = currentProgram.getReferenceManager();
    while (it.hasNext() && !monitor.isCancelled()) {
      Function f = it.next();
      long ea = f.getEntryPoint().getOffset();
      boolean code = (ea >= 0x08000000L && ea < 0x08070000L) || (ea >= 0x03001fa4L && ea < 0x03002ea0L);
      if (!code) continue;
      long bucket = ea & ~0x3FFFL;
      PrintWriter pw = files.get(bucket);
      if (pw == null) {
        pw = new PrintWriter(new FileWriter(String.format("%s/src/rom_%08x.c", outDir, bucket)));
        pw.println("// Ghidra pseudo-C for 0x" + Long.toHexString(bucket) + "-0x" + Long.toHexString(bucket+0x3fff));
        pw.println("// Raw decompiler output: NOT compilable as-is. See README.\n#include \"ghidra_types.h\"\n");
        files.put(bucket, pw);
      }
      Instruction ins = getInstructionAt(f.getEntryPoint());
      String isa = "?";
      if (ins != null) isa = ins.getLength() == 4 && ins.getMnemonicString().indexOf("bl")<0 && currentProgram.getProgramContext().getValue(currentProgram.getRegister("TMode"), f.getEntryPoint(), false) != null && currentProgram.getProgramContext().getValue(currentProgram.getRegister("TMode"), f.getEntryPoint(), false).intValue()==0 ? "arm" : "thumb";
      if (ins != null) { java.math.BigInteger v = currentProgram.getProgramContext().getValue(currentProgram.getRegister("TMode"), f.getEntryPoint(), false); isa = (v != null && v.intValue()==1) ? "thumb" : "arm"; }
      int callsIn = 0; for (Reference r : rm.getReferencesTo(f.getEntryPoint())) if (r.getReferenceType().isCall()) callsIn++;
      int callsOut = f.getCalledFunctions(monitor).size();
      DecompileResults res = di.decompileFunction(f, 60, monitor);
      boolean good = res != null && res.decompileCompleted();
      pw.println("// " + f.getName(true) + " @ 0x" + Long.toHexString(ea) + " (" + isa + ", " + f.getBody().getNumAddresses() + " bytes, " + callsIn + " callers)");
      if (good) { pw.println(res.getDecompiledFunction().getC()); ok++; }
      else pw.println("// decompilation failed: " + (res==null?"null":res.getErrorMessage()) + "\n");
      idx.printf("0x%08x,%s,%d,%s,%d,%d,%s%n", ea, f.getName(true), f.getBody().getNumAddresses(), isa, callsIn, callsOut, good);
      n++;
      if (n % 200 == 0) println("decompiled " + n);
    }
    for (PrintWriter pw : files.values()) pw.close();
    idx.close();
    // _start disassembly
    PrintWriter s = new PrintWriter(new FileWriter(outDir + "/crt0_disasm.txt"));
    Instruction i = getInstructionAt(toAddr(0x080000C8L));
    for (int k = 0; k < 120 && i != null; k++) { s.println(i.getAddress() + "  " + i); i = i.getNext(); }
    s.close();
    // strings
    PrintWriter st = new PrintWriter(new FileWriter(outDir + "/strings.txt"));
    for (Data d : currentProgram.getListing().getDefinedData(true)) if (d.hasStringValue()) st.println(d.getAddress() + "  " + d.getDefaultValueRepresentation());
    st.close();
    println("export done: " + n + " functions, " + ok + " decompiled");
  }
}
