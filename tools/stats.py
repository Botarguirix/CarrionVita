"""Estadisticas del desensamblado x64 de Carrion.exe (fase 0).
Uso: python3 stats.py carrion.exe dis_all.txt [salida.json]
Lee .pdata (limites exactos de funciones) y clasifica las instrucciones.
"""
import collections, json, re, struct, sys

exe, dis = sys.argv[1], sys.argv[2]
d = open(exe, "rb").read()
pe = struct.unpack_from("<I", d, 0x3C)[0]
nsec, optsz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
o = pe + 24
base = struct.unpack_from("<Q", d, o + 24)[0]
secs = {}
s = o + optsz
for _ in range(nsec):
    n = d[s:s + 8].rstrip(b"\0").decode()
    vs, va, rs, ro = struct.unpack_from("<IIII", d, s + 8)
    secs[n] = (va, vs, ro, rs)
    s += 40

va, vs, ro, rs = secs[".pdata"]
funcs = []
for i in range(vs // 12):
    b, e, u = struct.unpack_from("<III", d, ro + 12 * i)
    if b == 0: break
    funcs.append((b, e, u))
tva = secs[".text"][0]; tsz = secs[".text"][1]
mva = secs[".managed"][0]; msz = secs[".managed"][1]
def sec_of(rva):
    if tva <= rva < tva + tsz: return "runtime"
    if mva <= rva < mva + msz: return "managed"
    return "other"
# funciones "primarias" (no trozos encadenados: UNWIND_INFO flag CHAININFO=4)
def uflags(urva):
    off = urva - secs[".rdata"][0] + secs[".rdata"][2] if secs[".rdata"][0] <= urva < secs[".rdata"][0] + secs[".rdata"][1] else None
    if off is None:
        for n, (a, v, r, z) in secs.items():
            if a <= urva < a + v: off = urva - a + r
    return d[off] >> 3 if off is not None else -1
fstat = collections.Counter(); fsize = collections.defaultdict(int); chained = collections.Counter()
for b, e, u in funcs:
    k = sec_of(b); fstat[k] += 1; fsize[k] += e - b
    if uflags(u) & 4: chained[k] += 1
sizes = sorted((e - b for b, e, u in funcs if sec_of(b) == "managed"), reverse=True)

R64 = set("rax rbx rcx rdx rsi rdi rbp rsp r8 r9 r10 r11 r12 r13 r14 r15".split())
RX = set("r8 r9 r10 r11 r12 r13 r14 r15 r8d r9d r10d r11d r12d r13d r14d r15d r8w r9w r10w r11w r12w r13w r14w r15w r8b r9b r10b r11b r12b r13b r14b r15b".split())
line_re = re.compile(r"^\s+([0-9a-f]+):\s+(\S+)\s*(.*)$")
tok = re.compile(r"[a-z][a-z0-9]*")
mn = {"managed": collections.Counter(), "runtime": collections.Counter()}
cnt = collections.Counter()
for line in open(dis, errors="replace"):
    m = line_re.match(line)
    if not m: continue
    addr = int(m.group(1), 16) - base
    k = sec_of(addr)
    if k == "other": continue
    op, args = m.group(2), m.group(3).split("#")[0].split("<")[0]
    if op in ("rex", "rex.W", "data16", "lock", "rep", "repz", "repnz", "notrack", "bnd", "cs", "ds"):
        cnt[k + ":prefix_" + op] += 1
        parts = args.split(None, 1); op = parts[0] if parts else op; args = parts[1] if len(parts) > 1 else ""
    mn[k][op] += 1
    cnt[k + ":total"] += 1
    if op == "int3" or op == "(bad)": continue
    toks = set(tok.findall(args))
    # tamano de operacion de 64 bits: un registro de 64 bits como destino (no solo en direccion [..])
    dst = args.split(",")[0]
    if "[" not in dst and (set(tok.findall(dst)) & R64) and op not in ("push", "pop", "call", "jmp", "ret"):
        cnt[k + ":op64"] += 1
        if op in ("lea", "mov") and "[" in args: cnt[k + ":op64_ptrload"] += 1
        elif op in ("add", "sub", "imul", "shl", "shr", "sar", "and", "or", "xor", "cmp", "test", "inc", "dec", "neg", "not", "adc", "sbb", "mul", "div", "idiv"):
            cnt[k + ":op64_alu"] += 1
    elif "QWORD PTR" in dst and "xmm" not in args:
        cnt[k + ":op64"] += 1; cnt[k + ":op64_store"] += 1
    if toks & RX: cnt[k + ":uses_r8_15"] += 1
    if "[" in args: cnt[k + ":memop"] += 1
    if op.startswith("call"):
        cnt[k + (":call_ind" if ("[" in args or set(tok.findall(args)) & R64) else ":call_dir")] += 1
    if "xmm" in args or "ymm" in args:
        cnt[k + ":sse"] += 1
        if "ymm" in args: cnt[k + ":avx256"] += 1
    if op.startswith("v") and "xmm" in args: cnt[k + ":vex"] += 1
    if "gs:" in args or "fs:" in args: cnt[k + ":tls"] += 1

out = {"funcs": dict(fstat), "bytes": dict(fsize), "chained": dict(chained),
       "managed_top20": sizes[:20], "managed_median": sizes[len(sizes) // 2] if sizes else 0,
       "counts": dict(sorted(cnt.items())),
       "top_managed": mn["managed"].most_common(70), "top_runtime": mn["runtime"].most_common(40),
       "n_mnemonics_managed": len(mn["managed"]), "all_managed": sorted(mn["managed"])}
js = json.dumps(out, indent=1)
if len(sys.argv) > 3: open(sys.argv[3], "w").write(js)
print(js[:6000])
