// Descompila las funciones dadas (rva hex) a work/ghidra/desc_<rva>.c. Uso: -postScript Descompila.java <salida_dir> rva1 rva2 ...
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.address.*;
import ghidra.program.model.listing.*;
import ghidra.app.cmd.function.CreateFunctionCmd;
import ghidra.app.cmd.disassemble.DisassembleCommand;
import java.io.*;

public class Descompila extends GhidraScript {
    public void run() throws Exception {
        String[] a = getScriptArgs();
        DecompInterface d = new DecompInterface();
        d.openProgram(currentProgram);
        long base = currentProgram.getImageBase().getOffset();
        for (int i = 1; i < a.length; i++) {
            Address ad = toAddr(base + Long.parseLong(a[i], 16));
            Function f = getFunctionAt(ad);
            if (f == null) {
                new DisassembleCommand(ad, null, true).applyTo(currentProgram, monitor);
                new CreateFunctionCmd(ad).applyTo(currentProgram, monitor);
                f = getFunctionAt(ad);
            }
            String txt = f == null ? "// no se pudo crear la funcion\n" : d.decompileFunction(f, 120, monitor).getDecompiledFunction() == null ? "// fallo al descompilar\n" : d.decompileFunction(f, 120, monitor).getDecompiledFunction().getC();
            try (PrintWriter w = new PrintWriter(new FileWriter(a[0] + "/desc_" + a[i] + ".c"))) { w.print(txt); }
            println("hecho " + a[i]);
        }
    }
}
