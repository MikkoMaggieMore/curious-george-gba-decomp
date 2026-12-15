// Repair function boundaries and returns for old-GCC Thumb code. Arg: flowfix.json
//  1. BLs used as long branches inside one routine -> flow override BRANCH
//  2. delete fragment functions (no call and no data references)
//  3. clear ARM-mode junk inside Thumb routines, re-disassemble switch cases
//  4. register switch tables (computed-jump refs + JumpTable override)
//  5. rebuild bodies of affected routines
//  6. return types: "pop {r0}; bx r0" => void, "pop {rN}; bx rN" (N>0) => 32-bit value
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.*;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.lang.Register;
import ghidra.program.model.pcode.JumpTable;
import ghidra.program.model.symbol.*;
import java.math.BigInteger;
import java.nio.file.*;
import java.util.*;
import com.google.gson.*;

public class GbaRepair extends GhidraScript {
  Register tm;
  void thumb(Address a) throws Exception {
    if (getInstructionAt(a) != null) return;
    if (getInstructionContaining(a) != null || getDataContaining(a) != null) clearListing(a, a.add(1));
    currentProgram.getProgramContext().setValue(tm, a, a, BigInteger.ONE);
    new DisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
  }
  public void run() throws Exception {
    tm = currentProgram.getRegister("TMode");
    JsonObject j = JsonParser.parseString(Files.readString(Paths.get(getScriptArgs()[0]))).getAsJsonObject();
    FunctionManager fm = currentProgram.getFunctionManager();
    ReferenceManager rm = currentProgram.getReferenceManager();
    Set<Address> entries = new HashSet<>();
    for (JsonElement e : j.getAsJsonArray("entries")) entries.add(toAddr(e.getAsLong()));
    TreeSet<Address> entrySorted = new TreeSet<>(entries);
    Set<Address> touched = new HashSet<>();
    // 1. far branches
    int nfar = 0;
    for (JsonElement e : j.getAsJsonArray("far_branches")) {
      JsonArray p = e.getAsJsonArray();
      Instruction ins = getInstructionAt(toAddr(p.get(0).getAsLong()));
      if (ins == null) continue;
      ins.setFlowOverride(FlowOverride.BRANCH); nfar++;
      Address r = entrySorted.floor(ins.getAddress()); if (r != null) touched.add(r);
    }
    // 2. delete fragments: no CALL refs, no DATA refs, not a routine entry, not user-named
    int ndel = 0;
    List<Function> all = new ArrayList<>();
    for (Function f : fm.getFunctions(true)) all.add(f);
    for (Function f : all) {
      Address a = f.getEntryPoint();
      long off = a.getOffset();
      if (off < 0x08000000L || off >= 0x08070000L) continue;
      if (entries.contains(a)) continue;
      if (f.getSymbol().getSource() == SourceType.USER_DEFINED) continue;
      boolean keep = false;
      for (Reference r : rm.getReferencesTo(a)) {
        RefType t = r.getReferenceType();
        if (t.isCall() || t.isData()) {
          Instruction from = getInstructionAt(r.getFromAddress());
          if (from != null && from.getFlowOverride() == FlowOverride.BRANCH) continue;
          keep = true; break;
        }
      }
      if (keep) continue;
      Address r = entrySorted.floor(a); if (r != null) touched.add(r);
      fm.removeFunction(a); ndel++;
    }
    // 3+4. switch tables
    int ntab = 0, ncase = 0;
    Map<Address, List<Address>> tables = new HashMap<>();
    for (JsonElement e : j.getAsJsonArray("switch_tables")) {
      JsonObject t = e.getAsJsonObject();
      Address site = toAddr(t.get("site").getAsLong());
      List<Address> ts = new ArrayList<>();
      for (JsonElement x : t.getAsJsonArray("targets")) ts.add(toAddr(x.getAsLong()));
      tables.put(site, ts);
      Address r = entrySorted.floor(site); if (r != null) touched.add(r);
    }
    // clear ARM junk inside touched Thumb routines, then re-disassemble them
    for (Address r : touched) {
      Address next = entrySorted.higher(r);
      Address end = next == null ? r.add(0x100) : next.subtract(1);
      BigInteger m = currentProgram.getProgramContext().getValue(tm, r, false);
      if (m == null || m.intValue() != 1) continue;
      InstructionIterator it = currentProgram.getListing().getInstructions(new AddressSet(r, end), true);
      List<Instruction> armJunk = new ArrayList<>();
      while (it.hasNext()) {
        Instruction ins = it.next();
        BigInteger v = currentProgram.getProgramContext().getValue(tm, ins.getAddress(), false);
        if (v != null && v.intValue() == 0) armJunk.add(ins);
      }
      for (Instruction ins : armJunk) {
        Function f = fm.getFunctionAt(ins.getAddress()); if (f != null) fm.removeFunction(ins.getAddress());
        clearListing(ins.getAddress(), ins.getMaxAddress());
      }
      thumb(r);
    }
    for (Map.Entry<Address, List<Address>> e : tables.entrySet()) {
      for (Address t : e.getValue()) {
        thumb(t);
        rm.addMemoryReference(e.getKey(), t, RefType.COMPUTED_JUMP, SourceType.USER_DEFINED, CodeUnit.MNEMONIC);
        Function f = fm.getFunctionAt(t);
        if (f != null && f.getSymbol().getSource() != SourceType.USER_DEFINED && !entries.contains(t)) fm.removeFunction(t);
        ncase++;
      }
      ntab++;
    }
    for (JsonElement e : j.getAsJsonArray("far_branches")) thumb(toAddr(e.getAsJsonArray().get(1).getAsLong()));
    // 5. rebuild bodies (create the routine function if Ghidra had none)
    int nfix = 0;
    for (Address r : touched) {
      Function f = fm.getFunctionAt(r);
      if (f == null) { new CreateFunctionCmd(r).applyTo(currentProgram, monitor); f = fm.getFunctionAt(r); }
      if (f == null) continue;
      CreateFunctionCmd.fixupFunctionBody(currentProgram, f, monitor); nfix++;
    }
    for (Map.Entry<Address, List<Address>> e : tables.entrySet()) {
      Function f = fm.getFunctionContaining(e.getKey());
      if (f == null) continue;
      new JumpTable(e.getKey(), new ArrayList<>(e.getValue()), true).writeOverride(f);
      CreateFunctionCmd.fixupFunctionBody(currentProgram, f, monitor);
    }
    // 6. return types
    int nvoid = 0, nval = 0;
    for (Function f : fm.getFunctions(true)) {
      boolean anyVoid = false, anyVal = false, other = false;
      InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
      while (it.hasNext()) {
        Instruction ins = it.next();
        if (!ins.getFlowType().isTerminal()) continue;
        String mn = ins.getMnemonicString();
        if (mn.equals("bx") && !ins.getDefaultOperandRepresentation(0).equals("lr")) {
          String reg = ins.getDefaultOperandRepresentation(0);
          Instruction prev = ins.getPrevious();
          boolean popped = prev != null && prev.getMnemonicString().startsWith("pop") && prev.toString().contains(reg);
          if (popped && reg.equals("r0")) anyVoid = true;
          else if (popped) anyVal = true;
          else other = true;
        } else other = true;
      }
      if (other || (anyVoid && anyVal)) continue;
      if (anyVoid) { f.setReturnType(VoidDataType.dataType, SourceType.USER_DEFINED); nvoid++; }
      else if (anyVal) { f.setReturnType(Undefined4DataType.dataType, SourceType.USER_DEFINED); nval++; }
    }
    println(String.format("far branches %d, fragments deleted %d, switch tables %d (%d cases), bodies rebuilt %d, returns: void %d, value %d",
        nfar, ndel, ntab, ncase, nfix, nvoid, nval));
  }
}
