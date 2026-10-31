// Ghidra headless script. Output is reverse-engineering evidence, not buildable source.
import ghidra.app.script.GhidraScript;
import ghidra.app.decompiler.*;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.io.*;
import java.nio.charset.StandardCharsets;

public class ExportRecovered extends GhidraScript {
    public void run() throws Exception {
        File dir = new File(getScriptArgs()[0]); dir.mkdirs();
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        PrintWriter all = new PrintWriter(new File(dir,"block130_decompiled.c"), StandardCharsets.UTF_8);
        PrintWriter map = new PrintWriter(new File(dir,"functions.tsv"), StandardCharsets.UTF_8);
        PrintWriter refs = new PrintWriter(new File(dir,"references.tsv"), StandardCharsets.UTF_8);
        all.println("/* Decompiled from original block130.exe. Analysis evidence; not rebuild-ready. */");
        map.println("address\tname\tsize\tsignature\tdecompiled");
        refs.println("from\tto\ttype");
        FunctionIterator it = currentProgram.getFunctionManager().getFunctions(true);
        while (it.hasNext() && !monitor.isCancelled()) {
            Function f=it.next();
            if (f.isExternal()) continue;
            DecompileResults result=dec.decompileFunction(f,60,monitor);
            boolean ok=result.decompileCompleted();
            map.println(f.getEntryPoint()+"\t"+f.getName()+"\t"+f.getBody().getNumAddresses()+"\t"+f.getSignature()+"\t"+ok);
            all.println("\n/* Address: "+f.getEntryPoint()+"; size: "+f.getBody().getNumAddresses()+" */");
            if(ok) all.println(result.getDecompiledFunction().getC()); else all.println("/* "+result.getErrorMessage()+" */");
            for (ghidra.program.model.address.Address a:f.getBody().getAddresses(true)) {
                for(Reference r:currentProgram.getReferenceManager().getReferencesFrom(a))
                    refs.println(a+"\t"+r.getToAddress()+"\t"+r.getReferenceType());
            }
        }
        all.close();map.close();refs.close();dec.dispose();
    }
}
