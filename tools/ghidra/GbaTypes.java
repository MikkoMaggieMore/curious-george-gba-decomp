// Create class structs from fields.json, commit decompiler parameters for every function,
// lock old-GCC return types, and type the first parameter of class methods as `this`.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.data.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.pcode.*;
import ghidra.program.model.symbol.*;
import java.nio.file.*;
import java.util.*;
import com.google.gson.*;

public class GbaTypes extends GhidraScript {
  DataTypeManager dtm; CategoryPath cat = new CategoryPath("/game");
  Map<String, DataType> td = new HashMap<>();
  DataType typedef(String n, DataType base) {
    DataType t = new TypedefDataType(cat, n, base, dtm);
    return dtm.addDataType(t, DataTypeConflictHandler.REPLACE_HANDLER);
  }
  DataType kind(String k, int size) {
    switch (k) {
      case "ptr": case "vptr": return dtm.getPointer(VoidDataType.dataType);
      case "fnptr": return dtm.getPointer(new FunctionDefinitionDataType("code"));
      case "bool": return BooleanDataType.dataType;
      default: return td.getOrDefault(k, td.get(size == 1 ? "u8" : size == 2 ? "u16" : "u32"));
    }
  }
  int retRule(Function f) {   // 0 = unknown, 1 = void, 2 = 32-bit value
    boolean v = false, val = false;
    InstructionIterator it = currentProgram.getListing().getInstructions(f.getBody(), true);
    while (it.hasNext()) {
      Instruction ins = it.next();
      if (!ins.getFlowType().isTerminal()) continue;
      if (!ins.getMnemonicString().equals("bx")) return 0;
      String reg = ins.getDefaultOperandRepresentation(0);
      if (reg.equals("lr")) return 0;
      Instruction p = ins.getPrevious();
      if (p == null || !p.getMnemonicString().startsWith("pop") || !p.toString().contains(reg)) return 0;
      if (reg.equals("r0")) v = true; else val = true;
    }
    return (v && !val) ? 1 : (val && !v) ? 2 : 0;
  }
  public void run() throws Exception {
    dtm = currentProgram.getDataTypeManager();
    int tx = dtm.startTransaction("types");
    td.put("u8", typedef("u8", UnsignedCharDataType.dataType)); td.put("s8", typedef("s8", SignedCharDataType.dataType));
    td.put("u16", typedef("u16", UnsignedShortDataType.dataType)); td.put("s16", typedef("s16", ShortDataType.dataType));
    td.put("u32", typedef("u32", UnsignedIntegerDataType.dataType)); td.put("s32", typedef("s32", IntegerDataType.dataType));
    td.put("u64", typedef("u64", UnsignedLongLongDataType.dataType));
    JsonObject j = JsonParser.parseString(Files.readString(Paths.get(getScriptArgs()[0]))).getAsJsonObject();
    Map<String, DataType> classPtr = new HashMap<>();
    for (String cls : j.keySet()) {
      JsonObject c = j.getAsJsonObject(cls);
      StructureDataType s = new StructureDataType(cat, cls, c.get("size").getAsInt(), dtm);
      for (JsonElement fe : c.getAsJsonArray("fields")) {
        JsonArray f = fe.getAsJsonArray();
        int off = f.get(0).getAsInt(), sz = f.get(1).getAsInt();
        DataType dt = kind(f.get(2).getAsString(), sz);
        if (off + dt.getLength() > s.getLength()) continue;
        try { s.replaceAtOffset(off, dt, dt.getLength(), f.get(3).getAsString(), null); } catch (Exception e) { }
      }
      DataType added = dtm.addDataType(s, DataTypeConflictHandler.REPLACE_HANDLER);
      classPtr.put(cls, dtm.getPointer(added));
    }
    dtm.endTransaction(tx, true);
    DecompInterface di = new DecompInterface();
    di.toggleSyntaxTree(true); di.setSimplificationStyle("decompile");
    di.openProgram(currentProgram);
    int n = 0, typed = 0, rv = 0, rval = 0, fail = 0;
    for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
      if (monitor.isCancelled()) break;
      long ea = f.getEntryPoint().getOffset();
      if (!((ea >= 0x08000000L && ea < 0x08070000L) || (ea >= 0x03001fa4L && ea < 0x03002ea0L))) continue;
      DecompileResults r = di.decompileFunction(f, 60, monitor);
      if (r == null || !r.decompileCompleted() || r.getHighFunction() == null) { fail++; continue; }
      try {
        int rule = retRule(f);
        HighFunctionDBUtil.commitParamsToDatabase(r.getHighFunction(), true,
            rule == 0 ? HighFunctionDBUtil.ReturnCommitOption.COMMIT : HighFunctionDBUtil.ReturnCommitOption.NO_COMMIT, SourceType.ANALYSIS);
        if (rule == 1) { f.setReturnType(VoidDataType.dataType, SourceType.ANALYSIS); rv++; }
        if (rule == 2) { f.setReturnType(td.get("u32"), SourceType.ANALYSIS); rval++; }
        Namespace ns = f.getParentNamespace();
        String m = f.getName();
        if (ns != null && classPtr.containsKey(ns.getName()) && !m.equals("Create") && !m.equals("TypeId") && f.getParameterCount() > 0) {
          Parameter p0 = f.getParameter(0);
          p0.setDataType(classPtr.get(ns.getName()), SourceType.USER_DEFINED);
          try { p0.setName("this", SourceType.USER_DEFINED); } catch (Exception e) { p0.setName("self", SourceType.USER_DEFINED); }
          typed++;
        }
      } catch (Exception e) { fail++; }
      if (++n % 500 == 0) println("processed " + n);
    }
    println(String.format("functions %d, this-typed %d, return void %d, return value %d, failed %d", n, typed, rv, rval, fail));
  }
}
