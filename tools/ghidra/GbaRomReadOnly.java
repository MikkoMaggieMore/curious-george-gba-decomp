// Mark the cartridge ROM blocks read-only so the decompiler folds literal-pool loads
// (DAT_xxxxxxxx) into their constant values.
import ghidra.app.script.GhidraScript;
import ghidra.program.model.mem.MemoryBlock;
public class GbaRomReadOnly extends GhidraScript {
  public void run() throws Exception {
    for (MemoryBlock b : currentProgram.getMemory().getBlocks()) {
      long s = b.getStart().getOffset();
      println(b.getName() + " " + b.getStart() + " w=" + b.isWrite());
      if (s >= 0x08000000L && s < 0x0e000000L) b.setWrite(false);
    }
  }
}
