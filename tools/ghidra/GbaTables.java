// Create functions at addresses only reachable through data tables
// (vtables, factory table, pointer-to-member state tables).
// Arg: text file with one address per line; bit 0 set = Thumb.
import ghidra.app.script.GhidraScript;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.program.model.address.Address;
import java.math.BigInteger;
import java.nio.file.*;

public class GbaTables extends GhidraScript {
  public void run() throws Exception {
    var tm = currentProgram.getRegister("TMode");
    int made = 0, fail = 0;
    for (String line : Files.readAllLines(Paths.get(getScriptArgs()[0]))) {
      line = line.trim(); if (line.isEmpty()) continue;
      long v = Long.decode(line);
      Address a = toAddr(v & ~1L);
      if (getFunctionAt(a) != null) continue;
      if (getInstructionAt(a) == null) {
        if (getInstructionContaining(a) != null || getDataContaining(a) != null) clearListing(a, a.add(1));
        try { currentProgram.getProgramContext().setValue(tm, a, a, BigInteger.valueOf(v & 1)); } catch (Exception e) { fail++; continue; }
        new DisassembleCommand(a, null, true).applyTo(currentProgram, monitor);
      }
      // a target inside an existing function body becomes its own function
      if (new CreateFunctionCmd(a).applyTo(currentProgram, monitor)) made++; else fail++;
    }
    println("table functions created " + made + ", failed " + fail);
  }
}
