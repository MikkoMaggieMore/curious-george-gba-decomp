// Apply class names from names.tsv: kind<TAB>addr<TAB>namespace<TAB>name<TAB>comment
// kind = func (bit 0 of addr = Thumb) or label. Namespaces become Ghidra classes.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.math.BigInteger;
import java.nio.file.*;
import java.util.*;

public class GbaNames extends GhidraScript {
  Map<String, Namespace> spaces = new HashMap<>();
  Namespace ns(String name) throws Exception {
    if (name.isEmpty()) return currentProgram.getGlobalNamespace();
    Namespace n = spaces.get(name);
    if (n == null) {
      SymbolTable st = currentProgram.getSymbolTable();
      n = st.getNamespace(name, currentProgram.getGlobalNamespace());
      if (n == null) n = st.createClass(currentProgram.getGlobalNamespace(), name, SourceType.USER_DEFINED);
      spaces.put(name, n);
    }
    return n;
  }
  public void run() throws Exception {
    var tm = currentProgram.getRegister("TMode");
    // drop labels from earlier runs at every vtable/type-ID address in this file
    java.util.List<String> lines = Files.readAllLines(Paths.get(getScriptArgs()[0]));
    SymbolTable symtab = currentProgram.getSymbolTable();
    for (String line : lines) {
      String[] p = line.split("\t", -1);
      if (p.length < 5 || !p[0].equals("label")) continue;
      for (Symbol s : symtab.getSymbols(toAddr(Long.decode(p[1]))))
        if (s.getSource() == SourceType.USER_DEFINED && s.getSymbolType() == SymbolType.LABEL) s.delete();
    }
    int f = 0, l = 0, bad = 0;
    for (String line : lines) {
      String[] p = line.split("\t", -1);
      if (p.length < 5) continue;
      long v = Long.decode(p[1]);
      Address a = toAddr(p[0].equals("func") ? (v & ~1L) : v);
      try {
        if (p[0].equals("func")) {
          Function fn = getFunctionAt(a);
          if (fn == null) {
            if (getInstructionAt(a) == null) {
              if (getInstructionContaining(a) != null || getDataContaining(a) != null) clearListing(a, a.add(1));
              currentProgram.getProgramContext().setValue(tm, a, a, BigInteger.valueOf(v & 1));
              new DisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
            }
            new CreateFunctionCmd(a).applyTo(currentProgram, monitor);
            fn = getFunctionAt(a);
          }
          if (fn == null) { bad++; continue; }
          fn.setParentNamespace(ns(p[2]));
          fn.setName(p[3], SourceType.USER_DEFINED);
          if (!p[4].isEmpty()) fn.setComment(p[4]);
          f++;
        } else {
          Symbol s = createLabel(a, p[3], ns(p[2]), true, SourceType.USER_DEFINED);
          if (!p[4].isEmpty()) setPlateComment(a, p[4]);
          l++;
        }
      } catch (Exception e) { bad++; println("skip " + line.split("\t")[1] + " " + p[3] + ": " + e.getMessage()); }
    }
    println("named " + f + " functions, " + l + " labels, " + bad + " skipped; classes: " + spaces.size());
  }
}
