"""Traductor estatico x86-64 (codigo .NET CoreRT de Carrion) -> C para la Vita. PROTOTIPO de fase 0.

Uso: python3 -I x64c.py EXE DESENSAMBLADO SALIDA_DIR [muestra=0.1] [archivo_max_bytes]
  DESENSAMBLADO: objdump -d -M intel --no-show-raw-insn del .exe entero.
Todo lo generado deriva del juego: solo en work/ (o ~/carr en WSL), nunca en el repositorio.

Modelo (ver docs/TRADUCTOR.md):
- Una funcion C por entrada de .pdata. Convencion Win64: rcx, rdx, r8, r9 y rsp entran como parametros,
  rax vuelve como resultado; xmm0-3 de entrada y xmm0 de salida en el global g_x[].
- Los 16 registros son uint64_t locales. Los que el ABI obliga a conservar (rbx, rbp, rsi, rdi, r12-r15)
  sobreviven a las llamadas como locales de C. Para el GC movil se guardan en g_cs[] antes de cada
  llamada y se releen despues (prototipo: todos los usados en la funcion; despues: solo los vivos).
- Direcciones: la imagen se carga por debajo de 4 GB en g_img; toda constante de la imagen es
  g_img + RVA. Un puntero x64 vale lo mismo que un puntero de la Vita (32 bits, parte alta 0).
- `call` escribe la direccion de retorno en la pila del juego (como x64) para que el desenrollador
  de .NET (traducido) encuentre los marcos.
- Saltos indirectos: tablas de switch relativas -> switch de C; el resto, dispatch().
"""
import collections, hashlib, os, re, struct, sys

IMGBASE = 0x140000000
R64 = ["rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"]
ALIAS = {}
for i, r in enumerate(R64):
    ALIAS[r] = (r, 64)
for a, b in zip(["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"], R64[:8]):
    ALIAS[a] = (b, 32)
for a, b in zip(["ax", "cx", "dx", "bx", "sp", "bp", "si", "di"], R64[:8]):
    ALIAS[a] = (b, 16)
for a, b in zip(["al", "cl", "dl", "bl", "spl", "bpl", "sil", "dil"], R64[:8]):
    ALIAS[a] = (b, 8)
for a, b in zip(["ah", "ch", "dh", "bh"], R64[:4]):
    ALIAS[a] = (b, "h")
for i in range(8, 16):
    ALIAS["r%dd" % i] = ("r%d" % i, 32); ALIAS["r%dw" % i] = ("r%d" % i, 16); ALIAS["r%db" % i] = ("r%d" % i, 8)
CALLEE = ["rbx", "rbp", "rsi", "rdi", "r12", "r13", "r14", "r15"]
SIZE = {"BYTE": 8, "WORD": 16, "DWORD": 32, "QWORD": 64, "XMMWORD": 128, "OWORD": 128}
UT = {8: "uint8_t", 16: "uint16_t", 32: "uint32_t", 64: "uint64_t"}
ST = {8: "int8_t", 16: "int16_t", 32: "int32_t", 64: "int64_t"}
MASK = {8: "0xFFull", 16: "0xFFFFull", 32: "0xFFFFFFFFull", 64: "0xFFFFFFFFFFFFFFFFull"}
CC = {"e": "zf", "z": "zf", "ne": "!zf", "nz": "!zf", "b": "cf", "c": "cf", "nae": "cf", "ae": "!cf", "nb": "!cf", "nc": "!cf",
      "be": "(cf|zf)", "na": "(cf|zf)", "a": "!(cf|zf)", "nbe": "!(cf|zf)", "l": "(sf!=of)", "nge": "(sf!=of)",
      "ge": "(sf==of)", "nl": "(sf==of)", "le": "(zf|(sf!=of))", "ng": "(zf|(sf!=of))", "g": "(!zf&&sf==of)",
      "nle": "(!zf&&sf==of)", "s": "sf", "ns": "!sf", "p": "pf", "pe": "pf", "np": "!pf", "po": "!pf", "o": "of", "no": "!of"}


def ISADDR(t):
    return re.match(r"^(0x)?[0-9a-f]{6,}$", t) is not None


class Unimpl(Exception):
    pass


class PE:
    def __init__(self, path):
        d = self.d = open(path, "rb").read()
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        nsec, optsz = struct.unpack_from("<H", d, pe + 6)[0], struct.unpack_from("<H", d, pe + 20)[0]
        self.secs = {}
        s = pe + 24 + optsz
        for _ in range(nsec):
            n = d[s:s + 8].rstrip(b"\0").decode()
            vs, va, rs, ro = struct.unpack_from("<IIII", d, s + 8)
            self.secs[n] = (va, vs, ro, rs)
            s += 40

    def managed_start(self):
        if os.environ.get("X64C_TODO_JUEGO"): return 0     # banco: su codigo se trata como codigo del juego (.managed)
        return self.secs[".managed"][0] if ".managed" in self.secs else 0xFFFFFFFF

    def guard_dispatch(self):
        """VA del puntero __guard_dispatch_icall_fptr (CFG): llamar por el equivale a 'call rax'."""
        if hasattr(self, "_gd"): return self._gd
        self._gd = None
        pe = struct.unpack_from("<I", self.d, 0x3C)[0]
        lc_rva = struct.unpack_from("<I", self.d, pe + 24 + 112 + 10 * 8)[0]
        if lc_rva and self.off(lc_rva) is not None:
            self._gd = struct.unpack_from("<Q", self.d, self.off(lc_rva) + 0x78)[0] or None
        return self._gd

    def off(self, rva):
        for va, vs, ro, rs in self.secs.values():
            if va <= rva < va + rs: return ro + rva - va
        return None

    def i32(self, rva):
        return struct.unpack_from("<i", self.d, self.off(rva))[0]

    def reloc_targets(self):
        """RVAs a las que apuntan las reubicaciones DIR64 (punteros absolutos en la imagen)."""
        if ".reloc" not in self.secs: return []
        va, vs, ro, rs = self.secs[".reloc"]
        out = []; p = ro; end = ro + vs
        while p + 8 <= end:
            page, size = struct.unpack_from("<II", self.d, p)
            if size < 8: break
            for j in range((size - 8) // 2):
                e = struct.unpack_from("<H", self.d, p + 8 + 2 * j)[0]
                if e >> 12 == 10:
                    o = self.off(page + (e & 0xFFF))
                    if o is not None: out.append(struct.unpack_from("<Q", self.d, o)[0] - IMGBASE)
            p += size
        return out

    def pdata(self):
        """Funciones de .pdata. Los trozos encadenados (UNW_FLAG_CHAININFO, codigo C++ de MSVC partido) se funden
        con la funcion anterior: todos son contiguos en este juego."""
        va, vs, ro, rs = self.secs[".pdata"]
        out = []
        for i in range(vs // 12):
            b, e, u = struct.unpack_from("<III", self.d, ro + 12 * i)
            if b == 0: break
            o = self.off(u & ~1) if not (u & 1) else None
            chained = o is not None and (self.d[o] >> 3) & 4
            if chained and out and out[-1][1] <= b <= out[-1][1] + 16:
                out[-1] = (out[-1][0], e)
            else:
                out.append((b, e))
        return out


line_re = re.compile(r"^\s+([0-9a-f]+):\s+(.*)$")


class Ins:
    __slots__ = ("a", "op", "args", "cmt", "pre")

    def __init__(self, a, text):
        self.a = a
        c = ""
        if "#" in text:
            text, c = text.split("#", 1)
        self.cmt = c.strip()
        text = re.sub(r"\s<[^>]*>", "", text).strip()
        self.pre = []
        parts = text.split(None, 1)
        while parts and parts[0] in ("rex", "rex.W", "rex.B", "rex.X", "rex.R", "rex.WB", "rex.WR", "rex.WX", "rex.RB",
                                     "data16", "lock", "rep", "repz", "repe", "repnz", "repne", "notrack", "bnd", "cs", "ds", "ss", "es"):
            self.pre.append(parts[0])
            parts = parts[1].split(None, 1) if len(parts) > 1 else []
        self.op = parts[0] if parts else "nop"
        self.args = split_args(parts[1]) if len(parts) > 1 else []


def split_args(s):
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch == "[": depth += 1
        elif ch == "]": depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip()); cur = ""
        else:
            cur += ch
    if cur.strip(): out.append(cur.strip())
    return out


def h(v):
    return "0x%Xull" % (v & 0xFFFFFFFFFFFFFFFF)


class Fn:
    def __init__(self, pe, b, e, ins, fnset):
        self.pe, self.b, self.e, self.ins, self.fnset = pe, b, e, ins, fnset
        self.out = []
        self.labels = set()
        self.used = set()
        self.ext = set()
        self.unimpl = collections.Counter()
        self.xmm_used = set()
        self.sw_targets = {}
        self.xmode = {}                       # n -> "f32"/"f64": xmm n como float/double escalar
        self.xk = collections.defaultdict(set)  # n -> usos vistos ("f32","f64","v","any")
        self.xpar = {}                        # union-find de copias entre xmm

    # ---------- operandos ----------
    def img(self, va):
        return "(uint64_t)(g_img + 0x%Xu)" % (va - IMGBASE)

    def addr(self, m, ins):
        """m = '[...]' (sin tamano). Devuelve expresion C uint64_t de la direccion."""
        inner = m[m.index("[") + 1:m.rindex("]")]
        seg = m[:m.index("[")].strip().rstrip(":")
        if "rip" in inner:
            tgt = int(ins.cmt.split()[0], 16)
            return self.img(tgt)
        terms = re.findall(r"[+-]?[^+-]+", inner.replace(" ", ""))
        parts = []
        for t in terms:
            sign = "-" if t.startswith("-") else "+"
            t = t.lstrip("+-")
            if "*" in t:
                r, sc = t.split("*")
                parts.append("%s%s*%s" % (sign, self.reg(r), sc))
            elif t in ALIAS:
                parts.append(sign + self.reg(t))
            else:
                parts.append("%s%s" % (sign, h(int(t, 16))))
        e = "".join(parts).lstrip("+")
        if seg in ("gs", "fs"):
            e = "g_teb+(%s)" % e
        return "(uint64_t)(%s)" % e

    def mem(self, op, ins, bits=None):
        m = re.match(r"(BYTE|WORD|DWORD|QWORD|XMMWORD|OWORD|TBYTE)? ?(PTR )?(.*)$", op)
        sz = SIZE.get(m.group(1), bits)
        rest = m.group(3)
        if not rest.startswith("[") and ":" in rest and "[" not in rest:
            # gs:0x58
            seg, off = rest.split(":")
            return sz, "(uint64_t)(g_teb+%s)" % h(int(off, 16))
        return sz, self.addr(rest, ins)

    def reg(self, r):
        base, sz = ALIAS[r]
        self.used.add(base)
        if sz == 64: return base
        if sz == "h": return "((%s>>8)&0xFF)" % base
        return "(%s&%s)" % (base, MASK[sz])

    def is_mem(self, op):
        return "[" in op or re.match(r"^(BYTE|WORD|DWORD|QWORD) PTR [a-z]s:", op) is not None

    def size_of(self, op, other=None):
        if op in ALIAS:
            s = ALIAS[op][1]
            return 8 if s == "h" else s
        m = re.match(r"(BYTE|WORD|DWORD|QWORD|XMMWORD)", op)
        if m: return SIZE[m.group(1)]
        if other is not None: return self.size_of(other)
        return 64

    def rd(self, op, ins, bits):
        if op in ALIAS: return self.reg(op)
        if self.is_mem(op):
            sz, a = self.mem(op, ins, bits)
            return "(uint64_t)M%d(%s)" % (sz, a)
        if re.match(r"^-?0x[0-9a-f]+$|^-?\d+$", op):
            v = int(op, 16) if "x" in op else int(op)
            return h(v & ((1 << bits) - 1))
        raise Unimpl("operando " + op)

    def wr(self, op, ins, val, bits):
        if op in ALIAS:
            base, sz = ALIAS[op]
            self.used.add(base)
            if sz == 64: return "%s=(uint64_t)(%s);" % (base, val)
            if sz == 32: return "%s=(uint32_t)(%s);" % (base, val)
            if sz == 16: return "%s=(%s&~0xFFFFull)|(uint16_t)(%s);" % (base, base, val)
            if sz == 8: return "%s=(%s&~0xFFull)|(uint8_t)(%s);" % (base, base, val)
            return "%s=(%s&~0xFF00ull)|((uint64_t)(uint8_t)(%s)<<8);" % (base, base, val)
        sz, a = self.mem(op, ins, bits)
        return "M%d(%s)=(%s)(%s);" % (sz, a, UT[sz], val)

    # ---------- flags ----------
    def flags_logic(self, res, bits):
        return "zf=((%s)&%s)==0; sf=((%s)>>%d)&1; cf=0; of=0; pf=PF(%s);" % (res, MASK[bits], res, bits - 1, res)

    def flags_add(self, a, b, res, bits, sub=False):
        m = MASK[bits]
        s = "zf=((%s)&%s)==0; sf=((%s)>>%d)&1; pf=PF(%s); " % (res, m, res, bits - 1, res)
        if sub:
            s += "cf=((%s)&%s)<((%s)&%s); of=((((%s)^(%s))&((%s)^(%s)))>>%d)&1;" % (a, m, b, m, a, b, a, res, bits - 1)
        else:
            s += "cf=((%s)&%s)<((%s)&%s); of=((~((%s)^(%s))&((%s)^(%s)))>>%d)&1;" % (res, m, a, m, a, b, a, res, bits - 1)
        return s

    # ---------- xmm ----------
    def x(self, op):
        n = int(op[3:]); self.xmm_used.add(n); return "x%d" % n

    def xn(self, op):
        return int(op[3:])

    def xrec(self, op, kind):
        if op.startswith("xmm"):
            self.xk[self.xn(op)].add(kind if kind in ("f32", "f64", "any") else "v")

    def xlink(self, a, b):
        ra, rb = self.xfind(self.xn(a)), self.xfind(self.xn(b))
        if ra != rb: self.xpar[ra] = rb

    def xfind(self, n):
        while self.xpar.get(n, n) != n: n = self.xpar[n]
        return n

    def xs(self, op):
        """modo escalar de un registro xmm (o None)"""
        return self.xmode.get(self.xn(op)) if op.startswith("xmm") else None

    def xrd(self, op, ins, kind):
        """kind: f32,f64,u32,u64,v128"""
        if op.startswith("xmm"):
            self.xrec(op, kind)
            x = self.x(op)
            md = self.xmode.get(self.xn(op))
            if md:
                if md != kind: raise ValueError("xmm escalar con otro tipo")
                return x
            return {"f32": x + ".f[0]", "f64": x + ".d[0]", "u32": x + ".u32[0]", "u64": x + ".u64[0]", "v128": x}[kind]
        sz, a = self.mem(op, ins)
        return {"f32": "MF32(%s)", "f64": "MF64(%s)", "u32": "M32(%s)", "u64": "M64(%s)", "v128": "MV(%s)"}[kind] % a

    # ---------- llamadas ----------
    def emit_call(self, target_expr, direct_rva, ins):
        ret = self.img(ins.a + self.ilen(ins))
        if direct_rva is not None:
            fn = "f_%X" % direct_rva
            self.ext.add(fn)
        else:
            fn = None
        self.used.update(["rax", "rcx", "rdx", "r8", "r9", "rsp"])
        cv = CONV.get(direct_rva) if direct_rva is not None and self.b >= self.pe.managed_start() else None
        if cv:
            # ayudante del runtime con convencion conocida (ver conv_runtime): solo lo que lee, y si es hoja no puede haber GC
            self.used.update(r for r in R64 if (cv[1] | cv[2]) >> RIDX[r] & 1)
            ain = "".join("g_ain[%d]=%s; " % (k, r) for k, r in enumerate(("rax", "r10", "r11")) if cv[1] >> RIDX[r] & 1)
            st = " ".join("g_cs[%d]=%s;" % (k, r) for k, r in enumerate(CALLEE) if cv[1] >> RIDX[r] & 1)
            ld = " ".join("%s=g_cs[%d];" % (r, k) for k, r in enumerate(CALLEE) if cv[2] >> RIDX[r] & 1)
            if cv[0] == "L":
                return "M64(rsp-8)=%s; %s%s @XOUT@ rax=%s(rsp-8,H,rcx,rdx,r8,r9@XA@); %s @XIN@" % (ret, ain, st, fn, ld)
            return "M64(rsp-8)=%s; %s%s @CSPILL@ @XOUT@ rax=%s(rsp-8,H,rcx,rdx,r8,r9@XA@); @CFILL@ %s @XIN@" % (ret, ain, st, fn, ld)
        ain = self.ain_store(direct_rva)
        # ayudantes del runtime (.text): convenciones propias (RhpByRefAssignRef lee y avanza rsi/rdi): pasar todos
        sp = "@CSPILLALL@" if (direct_rva is not None and direct_rva < self.pe.managed_start()) or self.b < self.pe.managed_start() else "@CSPILL@"
        if direct_rva is None:
            return ("{uint64_t t_=%s; M64(rsp-8)=%s; %s%s @XOUT@ rax=DISPATCH(t_)(rsp-8,H,rcx,rdx,r8,r9@XA@); @CFILL@ @XIN@}" % (target_expr, ret, ain, sp))
        return ("M64(rsp-8)=%s; %s%s @XOUT@ rax=%s(rsp-8,H,rcx,rdx,r8,r9@XA@); @CFILL@ @XIN@" % (ret, ain, sp, fn))

    def ain_store(self, direct_rva):
        """rax/r10/r11 como entradas implicitas: __chkstk (rax), despacho CFG (rax), despacho de interfaces (r11),
        barreras de escritura (conservan rax). Solo hacia el runtime (.text) y en saltos indirectos."""
        if direct_rva is not None and direct_rva >= self.pe.managed_start(): return ""
        cv = CONV.get(direct_rva) if direct_rva is not None and self.b >= self.pe.managed_start() else None
        if cv:
            self.used.update(r for r in ("rax", "r10", "r11") if cv[1] >> RIDX[r] & 1)
            return "".join("g_ain[%d]=%s; " % (k, r) for k, r in enumerate(("rax", "r10", "r11")) if cv[1] >> RIDX[r] & 1)
        if self.b >= self.pe.managed_start():
            # codigo del juego: r10/r11 solo llevan algo si esta funcion los escribio antes (despacho de interfaces: r11)
            # rax: ningun destino indirecto del juego lo lee (CFG va aparte; X64C_AIN_RAX=1 lo vuelve a pasar)
            rs = (["rax"] if os.environ.get("X64C_AIN_RAX") else []) + [x for x in ("r10", "r11") if x in self.defd]
            self.used.update(rs)
            return "".join("g_ain[%d]=%s; " % (("rax", "r10", "r11").index(x), x) for x in rs)
        self.used.update(["rax", "r10", "r11"])
        return "g_ain[0]=rax; g_ain[1]=r10; g_ain[2]=r11; "

    def ilen(self, ins):
        return self.next_addr[ins.a] - ins.a

    # ---------- traduccion ----------
    def run(self):
        body = self.run1()
        if self.xmm_used:
            groups = collections.defaultdict(set)
            for n in self.xmm_used: groups[self.xfind(n)].add(n)
            mode = {}
            for g in groups.values():
                ks = set().union(*(self.xk[n] for n in g)) - {"any"}
                if "v" in ks or len(ks) != 1: continue
                md = ks.pop()
                for n in g: mode[n] = md
            if mode:
                u0 = self.unimpl
                self.xmode = mode
                self.unimpl = collections.Counter()
                b2 = self.run1()
                if sum(self.unimpl.values()) > sum(u0.values()):   # algo no encajo: modo de 128 bits
                    self.xmode = {}; self.unimpl = u0
                else:
                    body = b2
        return self.emit(body)

    def run1(self):
        ins = self.ins
        self.next_addr = {}
        for i in range(len(ins)):
            self.next_addr[ins[i].a] = ins[i + 1].a if i + 1 < len(ins) else IMGBASE + self.e
        body = []
        self.defd = set()
        for k, i in enumerate(ins):
            try:
                c = self.tr(i, k)
            except Unimpl as ex:
                self.unimpl[i.op] += 1
                c = "UNIMPL(0x%X); /* %s %s */" % (i.a, i.op, ",".join(i.args))
            except (ValueError, KeyError, IndexError) as ex:
                self.unimpl[i.op + "?"] += 1
                c = "UNIMPL(0x%X); /* %s %s */" % (i.a, i.op, ",".join(i.args))
            body.append((i.a, c))
            try: d_ = use_def(self, i)[1]
            except Exception: d_ = ALL_MASK
            self.defd.update(x for x in ("r10", "r11") if d_ >> RIDX[x] & 1)
        return body

    def xv(self, n, field="f"):
        md = self.xmode.get(n)
        return "g_x[%d]%s" % (n, "" if not md else (".f[0]" if md == "f32" else ".d[0]"))

    def emit(self, body):
        name = getattr(self, "name", "f_%X" % self.b)
        xa = [n for n in sorted(self.xmm_used) if n < 4]
        def xarg(n):
            if n not in self.xmm_used: return "xa%d" % n          # no lo toca: pasa el que recibio
            md = self.xmode.get(n)
            return {"f32": "XA_F(x%d)", "f64": "(x%d)"}.get(md, "XA_V(x%d)") % n
        xargs = "," + ",".join(xarg(n) for n in range(4))
        # xmm0 de vuelta en g_x[0]; si la funcion no toca xmm0, vuelve el que recibio salvo que antes haya llamado a otra
        if 0 in self.xmm_used: xret = "%s=x0;" % self.xv(0); xret_ent = ""
        else:
            nc, mc = calls_before(self)
            rets = [k for k, x in enumerate(self.ins) if x.op == "ret"]
            mixed = any(nc[k] and mc[k] for k in rets)
            xret_ent = " g_x[0].u64[0]=BITS64(xa0);" if mixed else ""
            xret = {k: ("g_x[0].u64[0]=BITS64(xa0);" if (nc[k] and not mixed) else "") for k in rets}
        xin = ("x0=%s;" % self.xv(0)) if 0 in self.xmm_used else ""
        self.used.add("rax")
        last = self.ins[-1] if self.ins else None
        falls = last is not None and last.op not in ("ret", "jmp", "int3") and not last.op.startswith("ud")
        fall_ain = self.ain_store(self.e) if falls else ""      # antes de declarar: puede usar r10/r11
        regs =[r for r in R64 if r in self.used and r not in ("rsp", "rcx", "rdx", "r8", "r9")]
        o = ["uint64_t %s(X64_P) {" % name]
        spill = " ".join("g_cs[%d]=%s;" % (i, r) for i, r in enumerate(CALLEE) if r in self.used)
        live_in, live_out = liveness(self)
        nb = []
        for k_, (a_, c) in enumerate(body):
            if "@CSPILLALL@" in c:
                lv = [r for r in CALLEE if r in self.used and live_out[k_] >> RIDX[r] & 1]
                c = c.replace("@CSPILLALL@", " ".join("g_cs[%d]=%s;" % (CALLEE.index(r), r) for r in CALLEE if r in self.used))
                c = c.replace("@CFILL@", " ".join("%s=g_cs[%d];" % (r, CALLEE.index(r)) for r in lv))
            if "@CSPILL@" in c:
                lv = [r for r in CALLEE if r in self.used and live_out[k_] >> RIDX[r] & 1]
                # epoca del GC (g_cs[8]): sin GC dentro de la llamada, g_cs vuelve con los mismos valores; solo se relee si cambio
                # medido en la Vita (banco, 14-12): no compensa en ARM (los valores ya cruzan la llamada en la pila de C): solo con X64C_EPOCA=1
                if not EPOCA:
                    c = c.replace("@CSPILL@", " ".join("g_cs[%d]=%s;" % (CALLEE.index(r), r) for r in lv))
                    c = c.replace("@CFILL@", " ".join("%s=g_cs[%d];" % (r, CALLEE.index(r)) for r in lv))
                if lv and EPOCA: self.need_ep = True
                c = c.replace("@CSPILL@", " ".join(["g_cs[%d]=%s;" % (CALLEE.index(r), r) for r in lv] + (["ep_=g_cs[8];"] if lv else [])))
                c = c.replace("@CFILL@", ("if(__builtin_expect(g_cs[8]!=ep_,0)){%s}" % " ".join("%s=g_cs[%d];" % (r, CALLEE.index(r)) for r in lv)) if lv else "")
            c = c.replace("@XOUT@", "").replace("@XIN@", xin).replace("@XA@", xargs)
            c = c.replace("@XRET@", xret if isinstance(xret, str) else xret.get(k_, ""))
            nb.append((a_, c.replace("@SPILL@", spill)))
        body = nb
        entry_live = live_in[0] if live_in else 0
        def init(r):
            if r in CALLEE: return ("%s=g_cs[%d]" % (r, CALLEE.index(r))) if entry_live >> RIDX[r] & 1 else r
            if r in ("rax", "r10", "r11") and entry_live >> RIDX[r] & 1 and self.b < self.pe.managed_start(): return "%s=g_ain[%d]" % (r, ("rax", "r10", "r11").index(r))
            return ("%s=0" % r) if entry_live >> RIDX[r] & 1 else r
        if regs: o.append("  uint64_t %s;" % ", ".join(init(r) for r in regs))
        o.append("  int zf=0,sf=0,cf=0,of=0,pf=0; (void)zf;(void)sf;(void)cf;(void)of;(void)pf; X64_ENTRY(0x%Xu, rsp, rcx);%s%s" % (getattr(self, "rva", self.b),
                 " uint64_t ep_;" if getattr(self, "need_ep", False) else "",
                 " g_cs[8]++;" if self.b < self.pe.managed_start() and self.b not in CONV else "") + xret_ent)   # runtime que puede llegar al GC
        for ty, md in (("X128", None), ("float", "f32"), ("double", "f64")):
            ns = [n for n in sorted(self.xmm_used) if self.xmode.get(n) == md]
            ini = {None: "XV_A(xa%d)", "f32": "XF_A(xa%d)", "f64": "(xa%d)"}[md]
            if ns: o.append("  %s %s;" % (ty, ", ".join(("x%d=%s" % (n, ini % n)) if n < 4 else ("x%d" % n) for n in ns)))
        for a, c in body:
            if a in self.labels: o.append("L_%X:;" % a)
            o.append("  " + c)
        if falls:
            ain = fall_ain
            if self.e in self.fnset:
                self.ext.add("f_%X" % self.e)
                o.append("  {%s%s return f_%X(rsp,H,rcx,rdx,r8,r9%s);}" % (ain, spill, self.e, xargs))
            else:
                o.append("  {%s%s return TAILJMP(%s%s);}" % (ain, spill, self.img(IMGBASE + self.e), xargs))  # cae en la funcion siguiente
        else:
            o.append("  " + "{%s %s return rax;}" % (spill, xret if isinstance(xret, str) else ""))
        o.append("}")
        return "\n".join(o)

    def jt(self, a):
        rva = a - IMGBASE
        if self.b <= rva < self.e and a in self.next_addr:
            self.labels.add(a)
            return "goto L_%X;" % a
        fn = "f_%X" % rva
        if rva in self.fnset:
            self.ext.add(fn)
            self.used.update(["rcx", "rdx", "r8", "r9", "rsp"])
            return "{%s@SPILL@ return %s(rsp,H,rcx,rdx,r8,r9@XA@);}" % (self.ain_store(rva), fn)
        return "{%s@SPILL@ return TAILJMP(%s@XA@);}" % (self.ain_store(None), self.img(a))

    def marco(self):
        """(bytes que baja rsp en el prologo, rbp - rsp tras el): para lanzar una excepcion desde un fallo (x64_fallo).
        (0, 0) si la funcion reserva pila variable o no usa rbp como marco."""
        n = 0; r = None
        for k, i in enumerate(self.ins):
            a = i.args
            if i.op == "push": n += 8
            elif i.op == "sub" and a[0] == "rsp":
                if not re.match(r"0x[0-9a-f]+$", a[1]): return (0, 0)
                n += int(a[1], 16)
            elif i.op == "lea" and a[0] == "rbp":
                m = re.match(r"\[rsp(?:\+0x([0-9a-f]+))?\]$", a[1]); r = int(m.group(1) or "0", 16) if m else None; break
            elif i.op == "mov" and a[0] == "rbp" and a[1] == "rsp": r = 0; break
            elif k > 16: break
        if r is None: return (0, 0)
        for i in self.ins[k + 1:]:
            if i.op == "sub" and i.args[0] == "rsp": return (0, 0)
        return (n, r)

    def con_catch(self, src):
        """Funcion con bloques catch: el cuerpo pasa a b_X y f_X lo llama con un punto de retorno (x64_con_catch, banco/x64rt.c).
        Por cada punto de reanudacion R se genera f_R: la misma funcion empezando en R. Solo rbp y rsp valen ahi: el JIT de
        .NET Core 3.1 deja en la pila todo lo que cruza un catch."""
        s = src.replace("uint64_t f_%X(X64_P) {" % self.b, "static uint64_t b_%X(X64_P) {" % self.b, 1)
        out = [s, "static const struct x64_marco m_%X = {0x%Xu, 0x%Xu, b_%X, %d, %d};" % ((self.b, self.b, self.e, self.b) + self.marco()),
               "uint64_t f_%X(X64_P) { return x64_con_catch(&m_%X, rsp, H, rcx, rdx, r8, r9, xa0, xa1, xa2, xa3); }" % (self.b, self.b)]
        for r in CATCH[self.b]:
            g = Fn(self.pe, self.b, self.e, [Ins(IMGBASE + self.b - 1, "jmp 0x%x" % (IMGBASE + r))] + self.ins, self.fnset)
            g.name = "f_%X" % r; g.rva = r
            out.append(g.run()); self.ext |= g.ext
        return "\n".join(out)

    def switch_table(self, k, reg):
        """Patron: lea rT,[rip+T]; mov eT,[rT+rI*4]; lea rB,[rip+B]; add rT,rB; jmp rT"""
        ins = self.ins
        win = ins[max(0, k - 8):k]
        tbl = base = None
        n = None
        for j in range(len(win) - 1, -1, -1):
            w = win[j]
            if w.op == "lea" and "rip" in w.args[1] and base is None and tbl is None and any(x.op == "add" for x in win[j:]):
                base = int(w.cmt.split()[0], 16)
            elif w.op == "lea" and "rip" in w.args[1] and base is not None and tbl is None:
                tbl = int(w.cmt.split()[0], 16)
            elif w.op == "cmp" and tbl is not None and n is None:
                try: n = int(w.args[1], 16) + 1
                except ValueError: pass
        if tbl is None or base is None:
            # patron de MSVC: lea rB,[rip+X] (X = base de la imagen); mov eT,[rB+rI*4+TABLA]; add rT,rB; jmp rT (entradas = RVA)
            win = ins[max(0, k - 24):k]
            for j in range(len(win) - 1, -1, -1):
                w = win[j]
                m = re.match(r"DWORD PTR \[(r\w+)\+r\w+\*4\+0x([0-9a-f]+)\]", w.args[1]) if w.op == "mov" and len(w.args) == 2 else None
                if m and tbl is None:
                    breg = m.group(1); tbl = IMGBASE + int(m.group(2), 16)
                    for w2 in reversed(win[:j]):
                        if w2.op == "lea" and w2.args[0] == breg and "rip" in w2.args[1] and w2.cmt.split()[:1] == ["0x%x" % IMGBASE]:
                            base = IMGBASE; break
                elif w.op == "cmp" and tbl is not None and base is not None and n is None:
                    try: n = int(w.args[1], 16) + 1
                    except (ValueError, IndexError): pass
            if tbl is None or base is None: return None
        targets = []
        lim = n if n else 512
        for i in range(lim):
            off = self.pe.off(tbl - IMGBASE + 4 * i)
            if off is None: break
            t = base + struct.unpack_from("<i", self.pe.d, off)[0]
            if not (self.b <= t - IMGBASE < self.e):
                break                            # fin de la tabla (el cmp hallado puede no ser el del indice)
            if t not in self.next_addr:      # no es inicio de instruccion: la tabla ya termino (o entrada basura)
                if n: continue
                break
            targets.append(t)
        if not targets: return None
        cases = " ".join("case 0x%Xu: goto L_%X;" % (t - IMGBASE, t) for t in sorted(set(targets)))
        for t in targets: self.labels.add(t)
        self.sw_targets[self.ins[k].a] = sorted(set(targets))
        self.used.add(ALIAS[reg][0])
        return "switch ((uint32_t)(%s - (uint64_t)g_img)) { %s default: {@SPILL@ return TAILJMP(%s@XA@);} }" % (ALIAS[reg][0], cases, ALIAS[reg][0])

    def is_guard(self, t, i):
        g = self.pe.guard_dispatch()
        return bool(g) and "rip" in t and i.cmt.split()[:1] == ["0x%x" % g]

    def tr_extra(self, i, k):
        """Instrucciones poco frecuentes: cpuid, bits sueltos, SSE entero empaquetado."""
        op, a = i.op, i.args
        if op == "pause": return "X64_PAUSA();"
        if op in ("prefetchnta", "prefetchw", "prefetcht0", "prefetcht1", "prefetcht2", "lfence", "sfence"):
            return ";"
        if op == "mfence": return "__sync_synchronize();"
        if op == "cpuid":
            self.used.update(["rax", "rbx", "rcx", "rdx"])
            return "x64_cpuid(&rax,&rbx,&rcx,&rdx);"
        if op == "xgetbv":
            self.used.update(["rax", "rdx"])
            return "rax=0; rdx=0;"
        if op in ("pushf", "pushfq"):
            self.used.add("rsp")
            return "rsp-=8; M64(rsp)=0x202u|cf|(pf<<2)|(zf<<6)|(sf<<7)|(of<<11);"
        if op in ("bsr", "bsf"):
            bits = self.size_of(a[0], a[1])
            x = self.rd(a[1], i, bits)
            f = "%d-__builtin_clzll(a_)" % 63 if op == "bsr" else "__builtin_ctzll(a_)"
            return "{uint64_t a_=%s&%s; zf=(a_==0); if(a_){%s}}" % (x, MASK[bits], self.wr(a[0], i, "(uint64_t)(%s)" % f, bits))
        if op in ("bts", "btr", "btc"):
            bits = self.size_of(a[0], a[1])
            o_ = {"bts": "v_|m_", "btr": "v_&~m_", "btc": "v_^m_"}[op]
            if self.is_mem(a[0]) and not re.match(r"^0x[0-9a-f]+$|^[0-9]+$", a[1]):
                # cadena de bits en memoria: el indice con signo puede salirse del operando
                sz, ad = self.mem(a[0], i)
                idx = self.rd(a[1], i, bits)
                return ("{int64_t i_=(int64_t)(%s)(%s); uint64_t p_=(uint64_t)(%s)+(i_>>3); uint8_t v_=M8(p_), m_=1u<<(i_&7); cf=(v_&m_)!=0; M8(p_)=(uint8_t)(%s);}"
                        % (ST[bits], idx, ad, o_))
            idx = self.rd(a[1], i, bits)
            return "{uint64_t v_=%s, m_=1ull<<((%s)&%d); cf=(v_&m_)!=0; %s}" % (self.rd(a[0], i, bits), idx, bits - 1, self.wr(a[0], i, "(%s)" % o_, bits))
        if op == "movntps" or op == "movntdq" or op == "movntpd":
            sz, ad = self.mem(a[0], i)
            return "MV(%s)=%s;" % (ad, self.xrd(a[1], i, "v128"))
        if op in ("pmovmskb", "movmskps", "movmskpd"):
            f = {"pmovmskb": "X_PMOVMSKB", "movmskps": "X_MOVMSKPS", "movmskpd": "X_MOVMSKPD"}[op]
            return self.wr(a[0], i, "%s(%s)" % (f, self.xrd(a[1], i, "v128")), 32)
        bin_ = {"pcmpeqb", "pcmpeqw", "pcmpeqd", "pcmpgtb", "pcmpgtw", "pcmpgtd", "punpcklbw", "punpcklwd", "punpckldq", "punpckhbw",
                "punpckhwd", "psubb", "psubw", "psubd", "psubq", "paddb", "paddw", "paddd", "paddq", "packuswb", "pminub", "pmaxub", "pshufb",
                "cmpeqps", "cmpeqpd", "unpcklpd", "addps", "subps", "mulps", "addpd", "subpd", "mulpd"}
        if op in bin_:
            self.xrec(a[0], "v")
            d = self.x(a[0])
            return "%s=X_%s(%s,%s);" % (d, op.upper(), d, self.xrd(a[1], i, "v128"))
        if op in ("psrlw", "psrld", "psrlq", "psllw", "pslld", "psllq", "psraw", "psrad", "psrldq", "pslldq"):
            self.xrec(a[0], "v")
            d = self.x(a[0])
            n = ("%s.u64[0]" % self.xrd(a[1], i, "v128")) if a[1].startswith("xmm") else "0x%Xu" % int(a[1], 16)
            return "%s=X_%s(%s,%s);" % (d, op.upper(), d, n)
        if op == "shufpd":
            self.xrec(a[0], "v")
            d = self.x(a[0]); imm = int(a[2], 16)
            return "{X128 s_=%s, d_=%s; %s.u64[0]=d_.u64[%d]; %s.u64[1]=s_.u64[%d];}" % (self.xrd(a[1], i, "v128"), d, d, imm & 1, d, (imm >> 1) & 1)
        if op in ("cvtdq2pd", "cvtps2pd"):
            self.xrec(a[0], "v")
            d = self.x(a[0])
            if a[1].startswith("xmm"): src = self.xrd(a[1], i, "v128")
            else: sz, ad = self.mem(a[1], i); src = "({X128 t_; t_.u64[0]=M64(%s); t_.u64[1]=0; t_;})" % ad
            return "%s=X_%s(%s);" % (d, op.upper(), src)
        if op in ("cvtdq2ps", "cvttps2dq", "cvtps2dq"):
            self.xrec(a[0], "v")
            d = self.x(a[0])
            if a[1].startswith("xmm"): src = self.xrd(a[1], i, "v128")
            else: sz, ad = self.mem(a[1], i); src = "({X128 t_; t_.u64[0]=M64(%s); t_.u64[1]=M64((%s)+8); t_;})" % (ad, ad)
            return "%s=X_%s(%s);" % (d, op.upper(), src)
        if op == "cmpxchg16b":
            self.used.update(["rax", "rbx", "rcx", "rdx"])
            sz, ad = self.mem(a[0], i)
            return "zf=x64_cas128(%s,&rax,&rdx,rbx,rcx);" % ad
        if op in ("rcr", "rcl") and (len(a) == 1 or a[1] == "1" or a[1] == "0x1"):
            bits = self.size_of(a[0]); x = self.rd(a[0], i, bits); m = MASK[bits]
            if op == "rcr":
                r = "(((a_&%s)>>1)|((uint64_t)cf<<%d))" % (m, bits - 1); nc = "(int)(a_&1)"
            else:
                r = "(((a_<<1)|(uint64_t)cf)&%s)" % m; nc = "(int)((a_>>%d)&1)" % (bits - 1)
            return "{uint64_t a_=%s; uint64_t r_=%s; cf=%s; %s}" % (x, r, nc, self.wr(a[0], i, "r_", bits))
        if op in ("popf", "popfq"):
            self.used.add("rsp")
            return "{uint64_t f_=M64(rsp); rsp+=8; cf=f_&1; pf=(f_>>2)&1; zf=(f_>>6)&1; sf=(f_>>7)&1; of=(f_>>11)&1;}"
        if op == "lahf":
            self.used.add("rax")
            return "rax=(rax&~0xFF00ull)|((uint64_t)(0x2u|cf|(pf<<2)|(zf<<6)|(sf<<7))<<8);"
        if op in ("cvttpd2dq", "cvtpd2dq", "cvtpd2ps", "movlhps", "movhlps", "pshuflw"):
            self.xrec(a[0], "v"); d = self.x(a[0])
            src = self.xrd(a[1], i, "v128") if a[1].startswith("xmm") else None
            if src is None:
                sz, ad = self.mem(a[1], i); src = "({X128 t_; t_.u64[0]=M64(%s); t_.u64[1]=M64((%s)+8); t_;})" % (ad, ad)
            if op == "cvttpd2dq": return "{X128 s_=%s; %s.s32[0]=CVTT32(s_.d[0]); %s.s32[1]=CVTT32(s_.d[1]); %s.u64[1]=0;}" % (src, d, d, d)
            if op == "cvtpd2dq": return "{X128 s_=%s; %s.s32[0]=CVTT32(__builtin_rint(s_.d[0])); %s.s32[1]=CVTT32(__builtin_rint(s_.d[1])); %s.u64[1]=0;}" % (src, d, d, d)
            if op == "cvtpd2ps": return "{X128 s_=%s; %s.f[0]=(float)s_.d[0]; %s.f[1]=(float)s_.d[1]; %s.u64[1]=0;}" % (src, d, d, d)
            if op == "movlhps": return "{X128 s_=%s; %s.u64[1]=s_.u64[0];}" % (src, d)
            if op == "movhlps": return "{X128 s_=%s; %s.u64[0]=s_.u64[1];}" % (src, d)
            imm = int(a[2], 16)
            return "{X128 s_=%s; %s}" % (src, " ".join("%s.u16[%d]=s_.u16[%d];" % (d, j, (imm >> (2 * j)) & 3) for j in range(4)))
        if op == "movhpd" and a[0].startswith("xmm"):
            self.xrec(a[0], "v"); d = self.x(a[0]); sz, ad = self.mem(a[1], i)
            return "%s.u64[1]=M64(%s);" % (d, ad)
        if op in ("cvtss2si", "cvtsd2si"):
            bits = self.size_of(a[0])
            s_ = self.xrd(a[1], i, "f32" if "ss" in op else "f64") if a[1].startswith("xmm") else None
            if s_ is None:
                sz, ad = self.mem(a[1], i); s_ = ("MF32(%s)" if "ss" in op else "MF64(%s)") % ad
            return self.wr(a[0], i, "CVTT%d(__builtin_rint(%s))" % (bits, s_), bits)
        if op in ("ldmxcsr", "stmxcsr"):
            sz, ad = self.mem(a[0], i)
            return ("x64_mxcsr=M32(%s);" % ad) if op == "ldmxcsr" else ("M32(%s)=x64_mxcsr;" % ad)
        return None

    def tr(self, i, k):
        op, a = i.op, i.args
        if op in ("nop", "int3", "xchg") and (op != "xchg" or a[0] == a[1]) or op.startswith("nop"):
            return ";" if op != "int3" else "TRAP(0x%X);" % i.a
        r = self.tr_extra(i, k)
        if r is not None: return r
        if ("lock" in i.pre or op == "xchg") and a and any(self.is_mem(x) for x in a) and not getattr(self, "_in_lock", False):
            m_ = next(x for x in a if self.is_mem(x))
            sz, ad = self.mem(m_, i)
            bits = self.size_of(*a); m = MASK[bits]
            if op == "xchg":
                r_ = a[1] if m_ == a[0] else a[0]
                return "{uint64_t t_=x64_xchg%d(%s,%s); %s}" % (bits, ad, self.rd(r_, i, bits), self.wr(r_, i, "t_", bits))
            if op == "xadd":
                return "{uint64_t t_=x64_add%d(%s,%s); %s}" % (bits, ad, self.rd(a[1], i, bits), self.wr(a[1], i, "t_", bits))
            if op == "cmpxchg":
                return "{uint64_t d_=x64_cas%d(%s,rax,%s); if((d_&%s)==(rax&%s)) zf=1; else {zf=0; %s}}" % (
                    bits, ad, self.rd(a[1], i, bits), m, m, self.wr("eax" if bits == 32 else "rax", i, "d_", bits))
            # add/sub/inc/dec/or/and: el C de la instruccion normal, con la lectura cambiada por la operacion atomica y sin la escritura
            self._in_lock = True
            try:
                body = self.tr(i, k)
            finally:
                self._in_lock = False
            v = self.rd(a[1], i, bits) if len(a) > 1 else "1"
            fn, v = {"add": ("add", v), "inc": ("add", v), "sub": ("add", "0-(uint64_t)(%s)" % v), "dec": ("add", "0-(uint64_t)1"),
                     "or": ("or", v), "and": ("and", v)}[op]
            p = r"M%d\((?:\(uint64_t\)\()?%s\)?\)" % (bits, re.escape(ad[len("(uint64_t)("):-1] if ad.startswith("(uint64_t)(") else ad))
            body, n1 = re.subn(p + r"=\(uint%d_t\)\(r_\);" % bits, "", body)
            body, n2 = re.subn(p, lambda _: "x64_%s%d(%s,%s)" % (fn, bits, ad, v), body)
            assert n1 == 1 and n2 == 1, (i.a, op, n1, n2, body)
            return body
        if op in ("mov", "movabs"):
            bits = self.size_of(a[0], a[1])
            if op == "movabs" or (bits == 64 and re.match(r"^0x[0-9a-f]+$", a[1])):
                v = int(a[1], 16)
                if IMGBASE <= v < IMGBASE + 0x2000000:
                    return self.wr(a[0], i, self.img(v), 64)
            return self.wr(a[0], i, self.rd(a[1], i, bits), bits)
        if op in ("movzx", "movsx", "movsxd"):
            db, sb = self.size_of(a[0]), self.size_of(a[1])
            v = self.rd(a[1], i, sb)
            if op != "movzx": v = "(uint64_t)(int64_t)(%s)(%s)" % (ST[sb], v)
            return self.wr(a[0], i, v, db)
        if op == "lea":
            bits = self.size_of(a[0])
            return self.wr(a[0], i, self.addr(a[1][a[1].index("["):] if "[" in a[1] else a[1], i), bits)
        if op == "push":
            v = self.rd(a[0], i, 64) if a[0] in ALIAS or self.is_mem(a[0]) else h(int(a[0], 16))
            self.used.add("rsp")
            return "{uint64_t t_=%s; rsp-=8; M64(rsp)=t_;}" % v
        if op == "pop":
            self.used.add("rsp")
            return "{uint64_t t_=M64(rsp); rsp+=8; %s}" % self.wr(a[0], i, "t_", 64)
        if op in ("add", "sub", "adc", "sbb", "and", "or", "xor", "cmp", "test"):
            bits = self.size_of(a[0], a[1])
            x, y = self.rd(a[0], i, bits), self.rd(a[1], i, bits)
            if bits == 64 and re.match(r"^-?0x[0-9a-f]+$", a[1]):
                v = int(a[1], 16)
                if v >= 0x80000000 and v < 0x100000000 and op in ("add", "sub", "cmp", "and", "or", "xor", "test"):
                    pass
            if op == "xor" and a[0] == a[1]:
                return self.wr(a[0], i, "0", bits) + " zf=1; sf=0; cf=0; of=0; pf=1;"
            c = "{uint64_t a_=%s, b_=%s, r_;" % (x, y)
            if op == "add": c += " r_=a_+b_; %s" % self.flags_add("a_", "b_", "r_", bits)
            elif op == "adc": c += " r_=a_+b_+cf; %s" % self.flags_add("a_", "b_", "r_", bits)
            elif op in ("sub", "cmp"): c += " r_=a_-b_; %s" % self.flags_add("a_", "b_", "r_", bits, True)
            elif op == "sbb": c += " r_=a_-b_-cf; %s" % self.flags_add("a_", "b_", "r_", bits, True)
            elif op in ("and", "test"): c += " r_=a_&b_; %s" % self.flags_logic("r_", bits)
            elif op == "or": c += " r_=a_|b_; %s" % self.flags_logic("r_", bits)
            elif op == "xor": c += " r_=a_^b_; %s" % self.flags_logic("r_", bits)
            if op not in ("cmp", "test"): c += " " + self.wr(a[0], i, "r_", bits)
            return c + "}"
        if op in ("inc", "dec", "neg", "not"):
            bits = self.size_of(a[0])
            x = self.rd(a[0], i, bits)
            if op == "inc": c = "{uint64_t a_=%s, r_=a_+1; int c0=cf; %s cf=c0; %s}" % (x, self.flags_add("a_", "1", "r_", bits), self.wr(a[0], i, "r_", bits))
            elif op == "dec": c = "{uint64_t a_=%s, r_=a_-1; int c0=cf; %s cf=c0; %s}" % (x, self.flags_add("a_", "1", "r_", bits, True), self.wr(a[0], i, "r_", bits))
            elif op == "neg": c = "{uint64_t a_=%s, r_=0-a_; %s cf=(a_&%s)!=0; %s}" % (x, self.flags_add("0", "a_", "r_", bits, True), MASK[bits], self.wr(a[0], i, "r_", bits))
            else: c = self.wr(a[0], i, "~(%s)" % x, bits)
            return c
        if op in ("shl", "shr", "sar", "rol", "ror", "sal"):
            bits = self.size_of(a[0])
            x = self.rd(a[0], i, bits)
            cnt = "1" if len(a) == 1 else ("(%s&%d)" % (self.reg(a[1]), 63 if bits == 64 else 31) if a[1] in ALIAS else str(int(a[1], 16) & (63 if bits == 64 else 31)))
            m = MASK[bits]
            if op in ("shl", "sal"): r = "(a_<<n_)"
            elif op == "shr": r = "((a_&%s)>>n_)" % m
            elif op == "sar": r = "(uint64_t)(((int64_t)(%s)a_)>>n_)" % ST[bits]
            elif op == "rol": r = "(((a_<<n_)|((a_&%s)>>((%d-n_)%%%d)))&%s)" % (m, bits, bits, m)
            else: r = "((((a_&%s)>>n_)|(a_<<((%d-n_)%%%d)))&%s)" % (m, bits, bits, m)
            fl = "" if op in ("rol", "ror") else " if(n_){%s}" % self.flags_logic("r_", bits)
            return "{uint64_t a_=%s; unsigned n_=%s; uint64_t r_=%s;%s if(n_){%s}}" % (x, cnt, r, fl, self.wr(a[0], i, "r_", bits))
        if op == "imul":
            if len(a) == 1:
                bits = self.size_of(a[0])
                if bits == 64:
                    return "{uint64_t h_; rax=x64_muls(rax,%s,&h_); rdx=h_; cf=of=(h_!=(uint64_t)((int64_t)rax>>63));}" % self.rd(a[0], i, 64)
                if bits == 32:
                    return "{int64_t p_=(int64_t)(int32_t)rax*(int32_t)%s; rax=(uint32_t)p_; rdx=(uint32_t)(p_>>32); cf=of=((int64_t)(int32_t)p_!=p_);}" % self.rd(a[0], i, 32)
                raise Unimpl("imul1")
            bits = self.size_of(a[0])
            x = self.rd(a[1 if len(a) == 3 else 0], i, bits)
            y = self.rd(a[2] if len(a) == 3 else a[1], i, bits)
            return "{int64_t r_=(int64_t)(%s)(%s)*(int64_t)(%s)(%s); %s cf=of=0;}" % (ST[bits], x, ST[bits], y, self.wr(a[0], i, "r_", bits))
        if op in ("mul", "div", "idiv"):
            bits = self.size_of(a[0]); y = self.rd(a[0], i, bits)
            self.used.update(["rax", "rdx"])
            if bits == 64:
                if op == "mul": return "{uint64_t h_; rax=x64_mulu(rax,%s,&h_); rdx=h_; cf=of=(h_!=0);}" % y
                if op == "div": return "{uint64_t r_; rax=x64_divu(rdx,rax,%s,&r_); rdx=r_;}" % y
                return "{uint64_t r_; rax=x64_divs(rdx,rax,%s,&r_); rdx=r_;}" % y
            if bits == 32:
                if op == "mul": return "{uint64_t p_=(uint64_t)(uint32_t)rax*(uint32_t)%s; rax=(uint32_t)p_; rdx=(uint32_t)(p_>>32); cf=of=(rdx!=0);}" % y
                if op == "div": return "{uint64_t n_=((uint64_t)(uint32_t)rdx<<32)|(uint32_t)rax; uint32_t d_=(uint32_t)%s; rax=(uint32_t)(n_/d_); rdx=(uint32_t)(n_%%d_);}" % y
                return "{int64_t n_=(int64_t)(((uint64_t)(uint32_t)rdx<<32)|(uint32_t)rax); int32_t d_=(int32_t)%s; rax=(uint32_t)(int32_t)(n_/d_); rdx=(uint32_t)(int32_t)(n_%%d_);}" % y
            raise Unimpl(op)
        if op == "cdq":
            return "rdx=(uint32_t)((int32_t)rax>>31);"
        if op == "cqo":
            return "rdx=(uint64_t)((int64_t)rax>>63);"
        if op == "cdqe":
            return "rax=(uint64_t)(int64_t)(int32_t)rax;"
        if op.startswith("set") and op[3:] in CC:
            return self.wr(a[0], i, "(%s)?1:0" % CC[op[3:]], 8)
        if op.startswith("cmov") and op[4:] in CC:
            bits = self.size_of(a[0])
            return "if(%s){%s} %s" % (CC[op[4:]], self.wr(a[0], i, self.rd(a[1], i, bits), bits),
                                      "else {%s}" % self.wr(a[0], i, self.rd(a[0], i, bits), bits) if bits == 32 else "")
        if op == "jmp":
            t = a[0]
            if ISADDR(t): return self.jt(int(t, 16))
            if i.a - IMGBASE == REANUDA and t == "rax" and CATCH:
                self.used.update(["rax", "rsp"]); return "{@SPILL@ x64_reanudar(H,rsp,rax);}"
            if t in ALIAS:
                s = self.switch_table(k, t)
                if s: return s
                return "{%s@SPILL@ return TAILJMP(%s@XA@);}" % (self.ain_store(None), self.reg(t))
            if self.is_guard(t, i): return "{%s@SPILL@ return TAILJMP(rax@XA@);}" % self.ain_store(None)
            sz, ad = self.mem(t, i)
            return "{uint64_t t_=M64(%s); %s@SPILL@ return TAILJMP(t_@XA@);}" % (ad, self.ain_store(None))
        if op.startswith("j") and op[1:] in CC:
            return "if(%s){%s}" % (CC[op[1:]], self.jt(int(a[0], 16)))
        if op == "call":
            t = a[0]
            if ISADDR(t):
                rva = int(t, 16) - IMGBASE
                return self.emit_call(None, rva, i)
            if t in ALIAS: return self.emit_call(self.reg(t), None, i)
            if self.is_guard(t, i):
                self.used.add("rax"); return self.emit_call("rax", None, i)
            sz, ad = self.mem(t, i)
            return self.emit_call("M64(%s)" % ad, None, i)
        if op == "ret":
            return "{@SPILL@ @XRET@ return rax;}"
        if op in ("bt",):
            bits = self.size_of(a[0], a[1])
            return "cf=(%s>>(%s&%d))&1;" % (self.rd(a[0], i, bits), self.rd(a[1], i, bits), bits - 1)
        if op == "bswap":
            bits = self.size_of(a[0])
            return self.wr(a[0], i, "__builtin_bswap%d(%s)" % (bits, self.rd(a[0], i, bits)), bits)
        if op == "lzcnt":
            bits = self.size_of(a[0])
            x = self.rd(a[1], i, bits)
            return "{uint64_t a_=%s&%s; uint64_t r_=a_?__builtin_clzll(a_)-%d:%d; cf=(a_==0); zf=(r_==0); %s}" % (x, MASK[bits], 64 - bits, bits, self.wr(a[0], i, "r_", bits))
        if op == "xchg":
            bits = self.size_of(a[0], a[1])
            return "{uint64_t t_=%s; %s %s}" % (self.rd(a[0], i, bits), self.wr(a[0], i, self.rd(a[1], i, bits), bits), self.wr(a[1], i, "t_", bits))
        if op == "xadd":
            bits = self.size_of(a[0], a[1])
            return "{uint64_t t_=%s, s_=%s; %s %s}" % (self.rd(a[0], i, bits), self.rd(a[1], i, bits), self.wr(a[0], i, "t_+s_", bits), self.wr(a[1], i, "t_", bits))
        if op == "cmpxchg":
            bits = self.size_of(a[0], a[1])
            return "{uint64_t d_=%s; if((d_&%s)==(rax&%s)){zf=1; %s} else {zf=0; %s}}" % (
                self.rd(a[0], i, bits), MASK[bits], MASK[bits], self.wr(a[0], i, self.rd(a[1], i, bits), bits), self.wr("eax" if bits == 32 else "rax", i, "d_", bits))
        if op.startswith("stos") or op in ("movs", "movsb", "movsw", "movsq") or (op == "movsd" and (not a or ("[rdi]" in a[0] and "[rsi]" in a[1]))):
            bits = SIZE[a[0].split()[0]] if a else {"b": 8, "w": 16, "d": 32, "q": 64}[op[-1]]
            rep = any(p.startswith("rep") for p in i.pre)
            self.used.update(["rdi", "rsi", "rcx", "rax"])
            n = bits // 8
            if op.startswith("stos"):
                body = "M%d(rdi)=(%s)rax; rdi+=%d;" % (bits, UT[bits], n)
            else:
                body = "M%d(rdi)=M%d(rsi); rdi+=%d; rsi+=%d;" % (bits, bits, n, n)
            return ("while(rcx){%s rcx--;}" % body) if rep else body
        # ---- SSE escalar ----
        if op in ("movss", "movsd") and (a[0].startswith("xmm") or a[1].startswith("xmm")):
            k_ = "f32" if op == "movss" else "f64"
            if a[0].startswith("xmm") and a[1].startswith("xmm"):
                return "%s=%s;" % (self.xrd(a[0], i, k_), self.xrd(a[1], i, k_))
            if a[0].startswith("xmm"):
                x = self.x(a[0])
                if self.xs(a[0]): return "%s=%s;" % (self.xrd(a[0], i, k_), self.xrd(a[1], i, k_))
                return "%s.u64[0]=0; %s.u64[1]=0; %s=%s;" % (x, x, self.xrd(a[0], i, k_), self.xrd(a[1], i, k_))
            sz, ad = self.mem(a[0], i)
            return "%s(%s)=%s;" % ("MF32" if k_ == "f32" else "MF64", ad, self.xrd(a[1], i, k_))
        if op in ("movaps", "movups", "movdqu", "movdqa", "movapd", "movupd"):
            if a[0].startswith("xmm") and a[1].startswith("xmm"):
                self.xrec(a[0], "any"); self.xrec(a[1], "any"); self.xlink(a[0], a[1])
                return "%s=%s;" % (self.x(a[0]), self.x(a[1]))
            if a[0].startswith("xmm"):
                md = self.xs(a[0])
                if "rsp" in a[1] and op in ("movaps", "movdqa", "movapd") and self.xn(a[0]) >= 6:
                    if md: sz, ad = self.mem(a[1], i); return "%s=%s(%s);" % (self.x(a[0]), "MF32" if md == "f32" else "MF64", ad)
                    return "%s=%s;" % (self.x(a[0]), self.xrd(a[1], i, "v128"))
                self.xrec(a[0], "v")
                return "%s=%s;" % (self.x(a[0]), self.xrd(a[1], i, "v128"))
            sz, ad = self.mem(a[0], i)
            if "rsp" in a[0] and a[1].startswith("xmm") and op in ("movaps", "movdqa", "movapd") and self.xn(a[1]) >= 6:
                md = self.xs(a[1])
                if md: return "%s(%s)=%s;" % ("MF32" if md == "f32" else "MF64", ad, self.x(a[1]))
                return "MV(%s)=%s;" % (ad, self.x(a[1]))
            return "MV(%s)=%s;" % (ad, self.xrd(a[1], i, "v128"))
        if op in ("movd", "movq"):
            k_ = "u32" if op == "movd" else "u64"
            if a[0].startswith("xmm"):
                x = self.x(a[0]); self.xrec(a[0], "v")
                src = self.xrd(a[1], i, k_) if (a[1].startswith("xmm") or self.is_mem(a[1])) else self.rd(a[1], i, 32 if op == "movd" else 64)
                return "{uint64_t t_=%s; %s.u64[0]=0; %s.u64[1]=0; %s.%s[0]=t_;}" % (src, x, x, x, k_)
            if a[1].startswith("xmm"):
                if self.is_mem(a[0]):
                    sz, ad = self.mem(a[0], i)
                    return "M%s(%s)=%s;" % ("32" if op == "movd" else "64", ad, self.xrd(a[1], i, k_))
                return self.wr(a[0], i, self.xrd(a[1], i, k_), 32 if op == "movd" else 64)
        ar = {"add": "+", "sub": "-", "mul": "*", "div": "/"}
        m = re.match(r"^(add|sub|mul|div|sqrt|max|min)(ss|sd)$", op)
        if m:
            k_ = "f32" if m.group(2) == "ss" else "f64"
            d, s = self.xrd(a[0], i, k_), self.xrd(a[1], i, k_)
            f = "f" if k_ == "f32" else ""
            if m.group(1) == "sqrt": return "%s=sqrt%s(%s);" % (d, f, s)
            if m.group(1) == "max": return "%s=(%s>%s)?%s:%s;" % (d, d, s, d, s)
            if m.group(1) == "min": return "%s=(%s<%s)?%s:%s;" % (d, d, s, d, s)
            return "%s=%s%s%s;" % (d, d, ar[m.group(1)], s)
        m = re.match(r"^cmp(eq|lt|le|unord|neq|nlt|nle|ord)(ss|sd)$", op)
        if m:
            k_ = "f32" if m.group(2) == "ss" else "f64"
            x, y = self.xrd(a[0], i, k_), self.xrd(a[1], i, k_)
            c_ = {"eq": "a_==b_", "lt": "a_<b_", "le": "a_<=b_", "unord": "(a_!=a_||b_!=b_)", "neq": "!(a_==b_)",
                  "nlt": "!(a_<b_)", "nle": "!(a_<=b_)", "ord": "(a_==a_&&b_==b_)"}[m.group(1)]
            self.xrec(a[0], "v")
            dst = self.x(a[0]) + (".u32[0]" if k_ == "f32" else ".u64[0]")
            return "{double a_=%s, b_=%s; %s=(%s)?%s:0;}" % (x, y, dst, c_, "0xFFFFFFFFu" if k_ == "f32" else "0xFFFFFFFFFFFFFFFFull")
        if op in ("ucomiss", "comiss", "ucomisd", "comisd"):
            k_ = "f32" if op.endswith("ss") else "f64"
            x, y = self.xrd(a[0], i, k_), self.xrd(a[1], i, k_)
            return "{double a_=%s, b_=%s; if(a_!=a_||b_!=b_){zf=pf=cf=1;} else {zf=(a_==b_); cf=(a_<b_); pf=0;} of=sf=0;}" % (x, y)
        if op in ("xorps", "xorpd", "pxor", "andps", "andpd", "pand", "orps", "orpd", "por", "andnps", "pandn"):
            x = self.x(a[0])
            if op in ("xorps", "xorpd", "pxor") and a[0] == a[1]:
                self.xrec(a[0], "any")
                if self.xs(a[0]): return "%s=0;" % x
                return "%s.u64[0]=0; %s.u64[1]=0;" % (x, x)
            if op[0] != "p":
                self.xrec(a[0], "any")
                if a[1].startswith("xmm"): self.xrec(a[1], "any"); self.xlink(a[0], a[1])
                md = self.xs(a[0])
                if md:
                    w = 32 if md == "f32" else 64
                    if a[1].startswith("xmm"): src = "BITS%d(%s)" % (w, self.x(a[1]))
                    else: sz, ad = self.mem(a[1], i); src = "M%d(%s)" % (w, ad)
                    fn_ = {"x": "XOR", "a": "AND", "o": "OR"}[op[0]] if not op.startswith("andn") else "ANDN"
                    return "%s=F%d%s(%s,%s);" % (x, w, fn_, x, src)
            else:
                self.xrec(a[0], "v")
            s = self.x(a[1]) if (op[0] != "p" and a[1].startswith("xmm")) else self.xrd(a[1], i, "v128")
            o_ = {"x": "^", "a": "&", "o": "|", "p": None}[op[0]] if op[0] != "p" else {"pxor": "^", "pand": "&", "por": "|", "pandn": "&~"}[op]
            if op in ("andnps", "pandn"):
                return "{X128 s_=%s; %s.u64[0]=~%s.u64[0]&s_.u64[0]; %s.u64[1]=~%s.u64[1]&s_.u64[1];}" % (s, x, x, x, x)
            return "{X128 s_=%s; %s.u64[0]%s=s_.u64[0]; %s.u64[1]%s=s_.u64[1];}" % (s, x, o_, x, o_)
        cv = {"cvtss2sd": ("f64", "f32", "(double)"), "cvtsd2ss": ("f32", "f64", "(float)")}
        if op in cv:
            dk, sk, cast = cv[op]
            return "%s=%s%s;" % (self.xrd(a[0], i, dk), cast, self.xrd(a[1], i, sk))
        if op in ("cvtsi2ss", "cvtsi2sd"):
            bits = self.size_of(a[1])
            v = self.rd(a[1], i, bits)
            return "%s=(%s)(%s)(%s);" % (self.xrd(a[0], i, "f32" if op.endswith("ss") else "f64"), "float" if op.endswith("ss") else "double", ST[bits], v)
        if op in ("cvttss2si", "cvttsd2si"):
            bits = self.size_of(a[0])
            s = self.xrd(a[1], i, "f32" if "ss" in op else "f64")
            return self.wr(a[0], i, "CVTT%d(%s)" % (bits, s), bits)
        if op in ("shufps", "pshufd", "unpcklps", "punpcklqdq", "shufpd"):
            x = self.x(a[0]); self.xrec(a[0], "v"); s = self.xrd(a[1], i, "v128")
            if op == "pshufd":
                imm = int(a[2], 16)
                return "{X128 s_=%s; %s}" % (s, " ".join("%s.u32[%d]=s_.u32[%d];" % (x, j, (imm >> (2 * j)) & 3) for j in range(4)))
            if op == "punpcklqdq":
                return "{X128 s_=%s; %s.u64[1]=s_.u64[0];}" % (s, x)
            raise Unimpl(op)
        raise Unimpl(op)


RIDX = {r: i for i, r in enumerate(R64)}
ARGS_MASK = sum(1 << RIDX[r] for r in ("rcx", "rdx", "r8", "r9", "rsp"))
CLOB_MASK = sum(1 << RIDX[r] for r in ("rax", "rcx", "rdx", "r8", "r9", "r10", "r11"))
ALL_MASK = (1 << 16) - 1
PURE_DEF = {"mov", "movabs", "movzx", "movsx", "movsxd", "lea", "pop", "movd", "movq", "cvttss2si", "cvttsd2si", "lzcnt"}
NO_DEF = {"cmp", "test", "bt", "ucomiss", "ucomisd", "comiss", "comisd", "push"}


def regs_in(op):
    m = 0
    for t in re.findall(r"[a-z][a-z0-9]*", op):
        if t in ALIAS and ALIAS[t][0] in RIDX: m |= 1 << RIDX[ALIAS[t][0]]
    return m


def is_string_op(op, a):
    return op.startswith("stos") or op in ("movs", "movsb", "movsw", "movsq") or (op == "movsd" and (not a or ("[rdi]" in a[0] and len(a) > 1 and "[rsi]" in a[1])))


def use_def(fn, i):
    """Mascaras (usa, define) de los registros de proposito general de una instruccion. Conservador ante la duda."""
    op, a = i.op, i.args
    if op in ("nop", "int3") or op.startswith("nop"): return 0, 0
    if op == "call":
        g = (1 << RIDX["rax"]) if (a and fn.is_guard(a[0], i)) else 0
        t_ = a[0] if a else ""
        cv = CONV.get(int(t_, 16) - IMGBASE) if ISADDR(t_) and fn.b >= fn.pe.managed_start() else None
        if cv: return ARGS_MASK | g | cv[1], CLOB_MASK | cv[2]
        if not ISADDR(t_) or int(t_, 16) - IMGBASE < fn.pe.managed_start():
            g |= sum(1 << RIDX[r] for r in ("rax", "r10", "r11"))
        if (ISADDR(t_) and int(t_, 16) - IMGBASE < fn.pe.managed_start()) or fn.b < fn.pe.managed_start():
            g |= sum(1 << RIDX[r] for r in CALLEE)      # ayudantes del runtime: pueden leer rsi/rdi (igual que @CSPILLALL@)
        return ARGS_MASK | g | regs_in(a[0] if a else ""), CLOB_MASK
    if op == "ret": return ALL_MASK, 0
    if op == "jmp" or (op.startswith("j") and op[1:] in CC):
        t = a[0] if a else ""
        if ISADDR(t):
            rva = int(t, 16) - IMGBASE
            return (0, 0) if (fn.b <= rva < fn.e or op != "jmp") else (ALL_MASK, 0)
        return (regs_in(t), 0) if i.a in fn.sw_targets else (ALL_MASK, 0)
    if op in ("mul", "div", "idiv") or (op == "imul" and len(a) == 1):
        m = (1 << RIDX["rax"]) | (1 << RIDX["rdx"])
        return regs_in(a[0]) | m, m
    if op in ("cdq", "cqo"): return 1 << RIDX["rax"], 1 << RIDX["rdx"]
    if op == "cdqe": return 1 << RIDX["rax"], 1 << RIDX["rax"]
    if is_string_op(op, a):
        m = sum(1 << RIDX[r] for r in ("rdi", "rsi", "rcx", "rax"))
        return m, m
    if op == "push": return regs_in(a[0]) | (1 << RIDX["rsp"]), 1 << RIDX["rsp"]
    if op == "pop":
        d = a[0]
        if d in ALIAS: return 1 << RIDX["rsp"], regs_in(d) | (1 << RIDX["rsp"])
        return (1 << RIDX["rsp"]) | regs_in(d), 1 << RIDX["rsp"]
    if op == "cmpxchg16b":
        r4 = sum(1 << RIDX[r] for r in ("rax", "rbx", "rcx", "rdx"))
        return regs_in(a[0]) | r4, (1 << RIDX["rax"]) | (1 << RIDX["rdx"])
    if op in ("rcr", "rcl", "lahf"):
        m = regs_in(a[0]) if a else (1 << RIDX["rax"])
        return m, m
    if op in ("popf", "popfq"):
        return 1 << RIDX["rsp"], 1 << RIDX["rsp"]
    if op in ("xchg", "xadd", "cmpxchg"):
        m = regs_in(a[0]) | regs_in(a[1]) | ((1 << RIDX["rax"]) if op == "cmpxchg" else 0)
        return m, m
    if not a:
        d_ = {"cpuid": ("rax", "rbx", "rcx", "rdx"), "xgetbv": ("rax", "rdx"), "pushf": ("rsp",), "pushfq": ("rsp",)}.get(op, ())
        return ALL_MASK, sum(1 << RIDX[r] for r in d_)
    uses = 0; defs = 0
    for x in a[1:]: uses |= regs_in(x)
    d = a[0]
    if d in ALIAS and ALIAS[d][0] in RIDX:
        base, sz = ALIAS[d]; bit = 1 << RIDX[base]
        if op in NO_DEF:
            uses |= bit
        elif (op in PURE_DEF or (op == "xor" and len(a) > 1 and a[0] == a[1])) and sz in (32, 64):
            defs |= bit
            if op == "xor": uses &= ~bit
        else:
            uses |= bit; defs |= bit
    else:
        uses |= regs_in(d)
    return uses, defs


def calls_before(fn):
    """Por instruccion: (puede llegar sin haber llamado a nada, puede llegar tras una llamada)."""
    ins = fn.ins; n = len(ins); idx = {x.a: k for k, x in enumerate(ins)}
    succ = []
    for k, x in enumerate(ins):
        t = x.args[0] if x.args else ""; s_ = []
        if x.op in ("ret", "int3"): pass
        elif x.op == "jmp":
            if ISADDR(t) and int(t, 16) in idx: s_.append(idx[int(t, 16)])
            for tt in fn.sw_targets.get(x.a, []):
                if tt in idx: s_.append(idx[tt])
        elif x.op.startswith("j") and x.op[1:] in CC:
            if ISADDR(t) and int(t, 16) in idx: s_.append(idx[int(t, 16)])
            if k + 1 < n: s_.append(k + 1)
        elif k + 1 < n: s_.append(k + 1)
        succ.append(s_)
    nc = [False] * n; mc = [False] * n
    if n: nc[0] = True
    work = list(range(n))
    while work:
        k = work.pop()
        a_ = nc[k] and ins[k].op != "call"; b_ = mc[k] or (ins[k].op == "call" and (nc[k] or mc[k]))
        for s_ in succ[k]:
            if (a_ and not nc[s_]) or (b_ and not mc[s_]):
                nc[s_] |= a_; mc[s_] |= b_; work.append(s_)
    return nc, mc


def liveness(fn, ret_mask=None):
    ins = fn.ins; n = len(ins)
    idx = {x.a: k for k, x in enumerate(ins)}
    ud = [use_def(fn, x) for x in ins]
    if ret_mask is not None:      # convencion del runtime: ret devuelve rax; saltos de cola directos fuera solo pasan argumentos
        def fuera(x):
            t = x.args[0] if x.args else ""
            return x.op == "jmp" and ISADDR(t) and not (fn.b <= int(t, 16) - IMGBASE < fn.e)
        ud = [(ret_mask, 0) if x.op == "ret" else ((ARGS_MASK | (1 << RIDX["rax"]), 0) if fuera(x) else u) for x, u in zip(ins, ud)]
    succ = []
    for k, x in enumerate(ins):
        op = x.op; s_ = []
        t = x.args[0] if x.args else ""
        if op in ("ret", "int3"):
            pass
        elif op == "jmp":
            if ISADDR(t) and int(t, 16) in idx: s_.append(idx[int(t, 16)])
            for tt in fn.sw_targets.get(x.a, []):
                if tt in idx: s_.append(idx[tt])
        elif op.startswith("j") and op[1:] in CC:
            if ISADDR(t) and int(t, 16) in idx: s_.append(idx[int(t, 16)])
            if k + 1 < n: s_.append(k + 1)
        elif k + 1 < n:
            s_.append(k + 1)
        succ.append(s_)
    lin = [0] * n; lout = [0] * n
    changed = True
    while changed:
        changed = False
        for k in range(n - 1, -1, -1):
            o_ = 0
            for s_ in succ[k]: o_ |= lin[s_]
            if k == n - 1 and ins[k].op not in ("ret", "jmp", "int3"): o_ = ALL_MASK  # cae fuera de la funcion
            u, d = ud[k]
            i_ = u | (o_ & ~d)
            if o_ != lout[k] or i_ != lin[k]:
                lout[k] = o_; lin[k] = i_; changed = True
    return lin, lout


def load_dis(path, wanted):
    """Lee solo las instrucciones de las funciones pedidas (rangos RVA ordenados)."""
    ranges = sorted(wanted)
    by = collections.defaultdict(list)
    idx = 0
    starts = [b for b, e in ranges]
    import bisect
    for line in open(path, errors="replace"):
        m = line_re.match(line)
        if not m: continue
        a = int(m.group(1), 16)
        rva = a - IMGBASE
        j = bisect.bisect_right(starts, rva) - 1
        if j < 0: continue
        b, e = ranges[j]
        if rva >= e: continue
        by[b].append(Ins(a, m.group(2)))
    return by


def find_extra(pe, dis):
    """Funciones sin .pdata (hojas, stubs de CoreRT). Inicios: destinos de call directos y punteros reubicados
    (vtables, delegados) fuera de toda funcion conocida; despues, destinos de saltos que vienen de OTRA region
    (llamadas de cola). Cada una termina donde empieza la siguiente funcion."""
    import bisect
    fs = sorted(pe.pdata()); starts = [b for b, e in fs]
    tv = pe.secs[".text"][0]; te = tv + pe.secs[".text"][1]
    if ".managed" in pe.secs: te = max(te, pe.secs[".managed"][0] + pe.secs[".managed"][1])
    rx = re.compile(r"^\s+([0-9a-f]+):\s+(call|jmp|j[a-z]+)\s+0x(1[0-9a-f]{8})\b")
    def gap(r):
        if not (tv <= r < te): return False
        j = bisect.bisect_right(starts, r) - 1
        return not (j >= 0 and fs[j][0] <= r < fs[j][1])
    cand = set(); jumps = []; padc = set()
    ra = re.compile(r"^\s+([0-9a-f]+):\s+(\S+)")
    prev_end = True       # la instruccion anterior termina el flujo (ret/jmp/relleno)
    with open(dis) as f:
        for line in f:
            ma = ra.match(line)
            if ma:
                op_ = ma.group(2)
                pad = op_ in ("nop", "int3", "xchg") or op_.startswith("nop") or op_ in ("data16", "cs")
                if not pad and prev_end:
                    r0 = int(ma.group(1), 16) - IMGBASE
                    if gap(r0): padc.add(r0)      # codigo suelto tras relleno: stubs (unboxing) sin .pdata ni reubicacion
                prev_end = pad or op_ in ("ret", "jmp", "int3", "ud2") or op_.startswith("rep") and "ret" in line
            m = rx.match(line)
            if not m: continue
            src = int(m.group(1), 16) - IMGBASE; r = int(m.group(3), 16) - IMGBASE
            if not gap(r): continue
            if m.group(2) == "call": cand.add(r)
            else: jumps.append((src, r))
    for r in pe.reloc_targets():
        if gap(r): cand.add(r)
    # saltos a huecos desde otra region: llamadas de cola a funciones sin .pdata
    for _ in range(3):
        allst = sorted(set(starts) | cand)
        def region(x):
            k = bisect.bisect_right(allst, x) - 1
            return allst[k] if k >= 0 else -1
        add = {r for src, r in jumps if r not in cand and region(src) != region(r)}
        if not add: break
        cand |= add
    # inicios tras relleno: solo si ningun salto cruza el corte (si no, partirian una funcion y sus flags)
    js = sorted(jumps); jsrc = [a for a, b in js]
    allst = sorted(set(starts) | cand)
    for p_ in sorted(padc - cand):
        k = bisect.bisect_right(allst, p_)
        s0 = allst[k - 1] if k else tv; e0 = allst[k] if k < len(allst) else te
        if s0 == p_: continue
        bad = False
        for src, t in js[bisect.bisect_left(jsrc, s0):bisect.bisect_left(jsrc, e0)]:
            if (src < p_) != (t < p_) and s0 <= t < e0: bad = True; break
        if not bad:
            cand.add(p_); bisect.insort(allst, p_)
    allst = sorted(set(starts) | cand)
    out = []
    for r in sorted(cand):
        k = bisect.bisect_right(allst, r)
        out.append((r, allst[k] if k < len(allst) else te))
    return out


def all_funcs(pe, dis):
    ext = dis + ".extra"
    if not os.path.exists(ext):
        with open(ext + ".tmp", "w") as f:
            for b, e in find_extra(pe, dis): f.write("%X %X\n" % (b, e))
        os.replace(ext + ".tmp", ext)
    extra = [tuple(int(x, 16) for x in l.split()) for l in open(ext) if l.strip()]
    return sorted(set(pe.pdata()) | set(extra)), len(extra)


# Funciones de la CRT de MSVC sustituidas por su equivalente de C (usan x87). Se identifican por RVA y se
# comprueban por sus primeros bytes: con otro ejecutable no se aplican.
INTRINSICS = {
    # fmod(double x, double y): xmm0, xmm1 -> xmm0. La fmod de C es exacta (IEEE), igual que fprem.
    0x82890: ("4881ecb8000000660f7f742450", "fmod",
              "  g_x[0].d[0]=fmod(xa0, xa1); g_x[0].u64[1]=0; return 0;"),
}


def intrinsic(pe, b):
    it = INTRINSICS.get(b)
    if not it: return None
    sig, name, body = it
    o = pe.off(b)
    if o is None or pe.d[o:o + len(sig) // 2].hex() != sig: return None
    return "uint64_t f_%X(X64_P) {  /* %s de la CRT */\n%s\n}" % (b, name, body)


EPOCA = bool(os.environ.get("X64C_EPOCA"))
CATCH = {}  # rva de la funcion -> puntos de reanudacion tras un catch: ver puntos_catch
REANUDA = 0x3585E  # RhpCallCatchFunclet: "mov rsp,r8; jmp rax" (rax: punto de reanudacion)


def puntos_catch(pe, dis, funcs):
    """Un bloque catch es una funcion aparte que devuelve (lea rax,[rip+X]; epilogo; ret) la direccion X de OTRA funcion
    por la que sigue el programa. Devuelve {rva de esa funcion: [X...]}."""
    import bisect
    ms = pe.managed_start(); ini = [b for b, e in funcs]; res = collections.defaultdict(set)
    def de(rva):
        k = bisect.bisect_right(ini, rva) - 1
        return funcs[k] if k >= 0 and rva < funcs[k][1] else None
    pend = None
    for line in open(dis, errors="replace"):
        if pend is None and "lea    rax,[rip" not in line: continue
        m = line_re.match(line.rstrip("\n"))
        if not m: continue
        a = int(m.group(1), 16) - IMGBASE; t = m.group(2)
        if a < ms: continue
        if t.startswith("lea    rax,[rip"):
            x = int(t.split("#")[1].split()[0], 16) - IMGBASE; f, g = de(a), de(x)
            pend = (g[0], x) if f and g and f[0] != g[0] and x != g[0] and x >= ms else None
        elif re.match(r"(add|lea)\s+rsp,|pop\s|movaps xmm\d+,XMMWORD PTR \[r[sb]p", t): pass
        else:
            if t.startswith("ret"): res[pend[0]].add(pend[1])
            pend = None
    return res


CONV = {}   # rva del runtime -> (clase, lee, escribe): ver conv_runtime


def conv_runtime(pe, dis, funcs, fnset):
    """Convencion real de cada funcion del runtime (.text): que registros implicitos lee (rax/r10/r11 y conservados)
    y que conservados cambia. Clase L: hoja (sin call ni saltos fuera, salvo a otras L): no puede llegar al GC.
    Clase M: solo salta de cola a codigo del juego (.managed) o a L/M: convencion normal + lo que lee.
    El resto (llamadas, saltos indirectos) sigue con el protocolo completo."""
    ms = pe.managed_start()
    rt = [(b, e) for b, e in funcs if b < ms]
    by = load_dis(dis, rt)
    info = {}
    imp = sum(1 << RIDX[r] for r in ("rax", "r10", "r11")) | sum(1 << RIDX[r] for r in CALLEE)
    for b, e in rt:
        ins = by.get(b)
        while ins and (ins[-1].op in ("nop", "int3", "xchg", "data16", "cs") or ins[-1].op.startswith("nop")): ins = ins[:-1]
        if not ins: continue
        fn = Fn(pe, b, e, ins, fnset)
        try: fn.run()
        except Exception: continue
        if fn.unimpl: continue
        lin, _ = liveness(fn, ret_mask=(1 << RIDX["rax"]) | (1 << RIDX["rsp"]))
        reads = (lin[0] if lin else 0) & imp
        wr = 0; outs = set(); bad = False
        for k, x in enumerate(ins):
            u, d = use_def(fn, x); wr |= d
            t = x.args[0] if x.args else ""
            if x.op == "call" or x.op.startswith("ud") or x.op in ("int", "int3", "syscall"): bad = bad or x.op == "call"
            if x.op == "jmp" or (x.op.startswith("j") and x.op[1:] in CC):
                if ISADDR(t):
                    rv = int(t, 16) - IMGBASE
                    if not (b <= rv < e): outs.add(rv)
                elif x.a not in fn.sw_targets: bad = True
        last = ins[-1]
        if last.op not in ("ret", "jmp", "int3") and not last.op.startswith("ud"): outs.add(e)
        if bad: continue
        info[b] = [reads, wr & sum(1 << RIDX[r] for r in CALLEE), outs]
    cls = {b: ("L" if all(o in info for o in v[2]) else "M") for b, v in info.items()}
    for _ in range(20):           # punto fijo sobre los saltos de cola entre funciones del runtime
        ch = False
        for b, v in info.items():
            c = cls[b]; rd, wr = v[0], v[1]
            for o in v[2]:
                if o >= ms: c = "M" if c != "X" else c; continue
                if o not in info: c = "X"; break
                if cls[o] == "X": c = "X"; break
                if cls[o] == "M" and c == "L": c = "M"
                rd |= info[o][0]; wr |= info[o][1]
            if c != cls[b] or rd != v[0] or wr != v[1]: cls[b] = c; v[0] = rd; v[1] = wr; ch = True
        if not ch: break
    return {b: (cls[b], v[0], v[1]) for b, v in info.items() if cls[b] != "X"}


def load_conv(dis):
    p = dis + ".conv"
    if os.path.exists(p):
        for l in open(p):
            c, b, rd, wr = l.split(); CONV[int(b, 16)] = (c, int(rd, 16), int(wr, 16))


def main():
    if sys.argv[1] == "--conv":
        pe = PE(sys.argv[2]); fs, _ = all_funcs(pe, sys.argv[3]); cv = conv_runtime(pe, sys.argv[3], fs, set(b for b, e in fs))
        with open(sys.argv[3] + ".conv", "w") as f:
            for b, (c, rd, wr) in sorted(cv.items()): f.write("%s %X %X %X\n" % (c, b, rd, wr))
        print("convencion del runtime:", collections.Counter(c for c, _, _ in cv.values())); return
    if sys.argv[1] == "--catch":
        pe = PE(sys.argv[2]); fs, _ = all_funcs(pe, sys.argv[3]); cs = puntos_catch(pe, sys.argv[3], fs)
        with open(sys.argv[3] + ".catch", "w") as f:
            for b in sorted(cs): f.write("%X %s\n" % (b, " ".join("%X" % x for x in sorted(cs[b]))))
        print("funciones con catch: %d, puntos de reanudacion: %d" % (len(cs), sum(map(len, cs.values())))); return
    if sys.argv[1] == "--extra":
        pe = PE(sys.argv[2]); fs, n = all_funcs(pe, sys.argv[3]); print("funciones extra sin .pdata:", n); return
    exe, dis, outd = sys.argv[1], sys.argv[2], sys.argv[3]
    sel = sys.argv[4] if len(sys.argv) > 4 else "0.1"
    frac = float(sel) if not sel.startswith("rva:") else 0.0
    maxc = int(sys.argv[5]) if len(sys.argv) > 5 else 1 << 20
    pe = PE(exe)
    funcs, _ = all_funcs(pe, dis)
    load_conv(dis)
    if os.path.exists(dis + ".catch"):
        for l in open(dis + ".catch"): CATCH[int(l.split()[0], 16)] = [int(x, 16) for x in l.split()[1:]]
    mva, msz = pe.secs[".managed"][0:2] if ".managed" in pe.secs else (0, 0)
    fnset = set(b for b, e in funcs)
    if sel.startswith("rva:"):
        lo, hi = [int(x, 16) for x in sel[4:].split("-")]
        pick = [(b, e) for b, e in funcs if lo <= b < hi]
    else:
        pick = [(b, e) for b, e in funcs if mva <= b < mva + msz and
                int(hashlib.md5(b"%d" % b).hexdigest()[:8], 16) / 0xFFFFFFFF < frac]
    by = load_dis(dis, pick)
    os.makedirs(outd, exist_ok=True)
    stats = collections.Counter(); unimpl = collections.Counter()
    fi = 0; cur = []; cursz = 0; protos = set(); xbytes = 0
    def flush():
        nonlocal fi, cur, cursz
        if not cur: return
        with open(os.path.join(outd, "t%04d.c" % fi), "w") as f:
            f.write('#include "x64rt.h"\n')
            f.write("\n".join(cur) + "\n")
        fi += 1; cur = []; cursz = 0
    for b, e in pick:
        ins = by.get(b, [])
        if not ins: continue
        fn = Fn(pe, b, e, ins, fnset)
        src = intrinsic(pe, b) or fn.run()
        if b in CATCH: src = fn.con_catch(src)
        n = sum(1 for x in ins if x.op not in ("nop", "int3"))
        stats["funcs"] += 1; stats["ins"] += n; xbytes += e - b
        stats["unimpl"] += sum(fn.unimpl.values()); unimpl.update(fn.unimpl)
        decls = "".join("uint64_t %s(X64_P);\n" % x for x in sorted(fn.ext) if x != "f_%X" % b)
        cur.append(decls + src); cursz += len(src)
        if cursz > maxc: flush()
    flush()
    with open(os.path.join(outd, "dispatch_table.c"), "w") as f:
        done = [b for b, e in pick if by.get(b)]
        done = sorted(done + [r for b in done for r in CATCH.get(b, [])])
        f.write('#include "x64rt.h"\n')
        for b in done: f.write("uint64_t f_%X(X64_P);\n" % b)
        f.write("const struct x64_ent x64_table[] = {\n")
        for b in done: f.write("  {0x%Xu, f_%X},\n" % (b, b))
        f.write("};\nconst unsigned x64_table_n = %d;\n" % len(done))
    stats["x64_bytes"] = xbytes; stats["files"] = fi
    print(dict(stats))
    print("sin traducir:", unimpl.most_common(30))


if __name__ == "__main__":
    main()
