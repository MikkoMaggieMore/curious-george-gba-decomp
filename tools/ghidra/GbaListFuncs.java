import ghidra.app.script.GhidraScript;
import ghidra.program.model.listing.*;
import java.io.*;
public class GbaListFuncs extends GhidraScript {
  public void run() throws Exception {
    try (PrintWriter w = new PrintWriter(getScriptArgs()[0])) {
      for (Function f : currentProgram.getFunctionManager().getFunctions(true))
        w.println(f.getEntryPoint() + " " + f.getName(true) + " " + f.getBody().getNumAddresses());
    }
  }
}
