import ghidra.app.script.GhidraScript;
import ghidra.program.model.symbol.*;
import ghidra.program.model.listing.*;
public class GbaRefs extends GhidraScript {
  public void run() throws Exception {
    for (String s : getScriptArgs()) {
      var a = toAddr(s);
      for (Reference r : currentProgram.getReferenceManager().getReferencesTo(a)) {
        Instruction i = getInstructionAt(r.getFromAddress());
        Function f = getFunctionContaining(r.getFromAddress());
        println(s + " <- " + r.getFromAddress() + " " + r.getReferenceType() + " " + (i == null ? "data" : i.toString() + " fo=" + i.getFlowOverride()) + " in " + (f == null ? "-" : f.getName()));
      }
    }
  }
}
