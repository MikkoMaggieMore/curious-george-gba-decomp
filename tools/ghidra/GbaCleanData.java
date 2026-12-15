// Remove code Ghidra disassembled inside .rodata and assets (>= CODE_END), keeping the
// labels of any "functions" there, then delete code-region fragment functions whose
// only callers were that junk, and rebuild the bodies of the routines containing them.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;
public class GbaCleanData extends GhidraScript {
  static final long CODE_START = 0x08000000L, CODE_END = 0x0806a068L;
  public void run() throws Exception {
    Set<Address> protect = new HashSet<>();
    for (String l : java.nio.file.Files.readAllLines(java.nio.file.Paths.get(getScriptArgs()[0]))) if (!l.isBlank()) protect.add(toAddr(l.trim()));
    FunctionManager fm = currentProgram.getFunctionManager();
    ReferenceManager rm = currentProgram.getReferenceManager();
    SymbolTable st = currentProgram.getSymbolTable();
    Listing L = currentProgram.getListing();
    Address lo = toAddr(CODE_END), hi = toAddr(0x09ffffffL);
    // 1. functions above the code: keep their names as plain labels
    int nf = 0;
    List<Function> above = new ArrayList<>();
    for (Function f : fm.getFunctions(new AddressSet(lo, hi), true)) above.add(f);
    for (Function f : above) {
      Address a = f.getEntryPoint(); String n = f.getName(); Namespace ns = f.getParentNamespace();
      SourceType src = f.getSymbol().getSource();
      fm.removeFunction(a); nf++;
      if (src != SourceType.DEFAULT) st.createLabel(a, n, ns, src);
    }
    // 2. instructions above the code
    int ni = 0;
    List<Address> ins = new ArrayList<>();
    for (Instruction i : L.getInstructions(new AddressSet(lo, hi), true)) ins.add(i.getMinAddress());
    for (Address a : ins) { Instruction i = getInstructionAt(a); if (i != null) { L.clearCodeUnits(a, i.getMaxAddress(), false); ni++; } }
    // 3. fragments in the code region left without real callers
    int nd = 0; Set<Address> touched = new HashSet<>();
    List<Function> code = new ArrayList<>();
    for (Function f : fm.getFunctions(new AddressSet(toAddr(CODE_START), toAddr(CODE_END - 1)), true)) code.add(f);
    for (Function f : code) {
      Address a = f.getEntryPoint();
      if (f.getSymbol().getSource() == SourceType.USER_DEFINED || f.getSymbol().getSource() == SourceType.IMPORTED) continue;
      boolean keep = protect.contains(a);
      if (!keep) for (Reference r : rm.getReferencesTo(a)) {
        RefType t = r.getReferenceType();
        if (t.isCall() || t.isData()) {
          Instruction from = getInstructionAt(r.getFromAddress());
          if (from != null && from.getFlowOverride() == FlowOverride.BRANCH) continue;
          keep = true; break;
        }
      }
      if (keep) continue;
      fm.removeFunction(a); nd++;
      Function host = fm.getFunctionContaining(a.subtract(2));
      if (host != null) touched.add(host.getEntryPoint());
    }
    for (Address a : touched) CreateFunctionCmd.fixupFunctionBody(currentProgram, fm.getFunctionAt(a), monitor);
    println("above-code functions removed " + nf + ", junk instructions cleared " + ni + ", fragments deleted " + nd + ", bodies rebuilt " + touched.size());
  }
}
