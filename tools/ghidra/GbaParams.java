// Add the register parameters the decompiler reports as in_r0..in_r3 (functions whose
// prototype was locked too small), type `this` in class methods, and give the libgcc
// _call_via_rN stubs a four-register signature so call arguments are shown.
// Repeats until no function changes (a callee's new parameters can expose a caller's).
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;
import java.util.regex.*;
public class GbaParams extends GhidraScript {
  public void run() throws Exception {
    DataTypeManager dtm = currentProgram.getDataTypeManager();
    DataType u32 = dtm.getDataType(new CategoryPath("/game"), "u32");
    if (u32 == null) u32 = UnsignedIntegerDataType.dataType;
    FunctionManager fm = currentProgram.getFunctionManager();
    // _call_via_rN stubs
    for (Function f : fm.getFunctions(true)) {
      if (!f.getName().startsWith("_call_via_r")) continue;
      List<Variable> ps = new ArrayList<>();
      for (int i = 0; i < 4; i++) ps.add(new ParameterImpl("r" + i, u32, currentProgram));
      f.replaceParameters(ps, Function.FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, SourceType.USER_DEFINED);
      f.setReturnType(u32, SourceType.USER_DEFINED);
    }
    DecompileOptions o = new DecompileOptions(); o.grabFromProgram(currentProgram); o.setRespectReadOnly(true);
    DecompInterface di = new DecompInterface(); di.setOptions(o); di.openProgram(currentProgram);
    Pattern in = Pattern.compile("\\bin_r([0-3])\\b");
    int total = 0, typed = 0;
    for (int pass = 0; pass < 3; pass++) {
      int changed = 0;
      for (Function f : fm.getFunctions(true)) {
        if (monitor.isCancelled()) return;
        long ea = f.getEntryPoint().getOffset();
        if (!((ea >= 0x08000000L && ea < 0x0806a068L) || (ea >= 0x03001fa4L && ea < 0x03002ea0L))) continue;
        if (f.getName().startsWith("_call_via_r")) continue;
        String ns = f.getParentNamespace() == null ? "" : f.getParentNamespace().getName();
        DataType cls = ns.isEmpty() ? null : dtm.getDataType(new CategoryPath("/game"), ns);
        boolean method = cls instanceof Structure && !f.getName().equals("Create") && !f.getName().equals("TypeId");
        DecompileResults r = di.decompileFunction(f, 60, monitor);
        if (r == null || !r.decompileCompleted()) continue;
        String c = r.getDecompiledFunction().getC();
        int need = -1;
        Matcher m = in.matcher(c);
        while (m.find()) need = Math.max(need, Integer.parseInt(m.group(1)));
        boolean thisWrong = method && f.getParameterCount() > 0 && !(f.getParameter(0).getDataType() instanceof Pointer
            && ((Pointer) f.getParameter(0).getDataType()).getDataType() == cls);
        if (need < f.getParameterCount() && !thisWrong) continue;
        List<Variable> ps = new ArrayList<>();
        int count = Math.max(need + 1, f.getParameterCount());
        for (int i = 0; i < count; i++) {
          Parameter old = i < f.getParameterCount() ? f.getParameter(i) : null;
          DataType t = old != null ? old.getDataType() : u32;
          String name = old != null ? old.getName() : "param_" + (i + 1);
          if (i == 0 && method) { t = dtm.getPointer(cls); name = "this"; }
          ps.add(new ParameterImpl(name, t, currentProgram));
        }
        try {
          f.replaceParameters(ps, Function.FunctionUpdateType.DYNAMIC_STORAGE_ALL_PARAMS, true, SourceType.USER_DEFINED);
          changed++; if (method) typed++;
        } catch (Exception e) { println("failed " + f.getEntryPoint() + ": " + e.getMessage()); }
      }
      total += changed;
      println("pass " + pass + ": changed " + changed);
      if (changed == 0) break;
    }
    println("parameter fixes " + total + ", methods typed " + typed);
  }
}
