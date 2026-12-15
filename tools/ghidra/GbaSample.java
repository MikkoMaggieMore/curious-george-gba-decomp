// Decompile a few functions (args: output file, then addresses) to check output quality.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import java.io.*;
public class GbaSample extends GhidraScript {
  public void run() throws Exception {
    String[] a = getScriptArgs();
    DecompInterface di = new DecompInterface(); ghidra.app.decompiler.DecompileOptions o = new ghidra.app.decompiler.DecompileOptions(); o.grabFromProgram(currentProgram); println("ro=" + o.isRespectReadOnly()); o.setRespectReadOnly(true); di.setOptions(o); di.openProgram(currentProgram);
    PrintWriter pw = new PrintWriter(new FileWriter(a[0]));
    for (int i = 1; i < a.length; i++) {
      Function f = getFunctionAt(toAddr(Long.decode(a[i])));
      if (f == null) { pw.println("// no function at " + a[i]); continue; }
      DecompileResults r = di.decompileFunction(f, 300, monitor);
      pw.println("// " + f.getName(true) + " @ " + f.getEntryPoint() + " body " + f.getBody().getNumAddresses() + " bytes");
      pw.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// FAILED " + r.getErrorMessage());
    }
    pw.close();
  }
}
