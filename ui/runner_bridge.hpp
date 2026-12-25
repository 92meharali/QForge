#pragma once

// The Python half of runner.cpp. It runs the user's code, finds the circuit and writes it as a QForge circuit,
// using only gates that QForge can draw. Larger gates become named blocks and open parameters become knobs.
// Split up, because some compilers limit the length of one string.
namespace runner {
inline const char* const bridge[] = {R"PY(
import inspect, itertools, json, math, os, re, sys, traceback

os.environ.setdefault("MPLBACKEND", "Agg")  # plots must not open windows
framework, code_path, result_path = sys.argv[1:4]
MOST_QUBITS, MOST_GATES, MOST_KNOBS = 20, 2000, 64
START = math.pi / 4  # where open parameters begin, since many circuits do nothing at 0
SOURCE = "<your code>"


class Problem(Exception):
    pass


def tidy(name):
    """A block's name as shown on screen."""
    name = str(name).encode("ascii", "ignore").decode().strip()
    inverse = re.fullmatch(r"Adjoint\((.*)\)", name)
    if inverse:
        name = inverse[1] + " inverse"
    name = re.sub(r"_o\d+$", "", name)  # Qiskit's mark for controls that wait for a 0
    if name.endswith("_dg"):
        name = name[:-3] + " inverse"
    if not name or re.match(r"(c*_?circuit-?\d*|annotated|unitary)\b", name):
        return "Block"
    first = name.split(" ")[0]
    longer = {"ApproxTimeEvolution": "Evolution", "TrotterProduct": "Evolution", "MultiControlledX": "MCX", "AngleEmbedding": "Embedding",
              "StronglyEntanglingLayers": "Layers", "BasicEntanglerLayers": "Layers", "GroverOperator": "Grover"}
    if first in longer:
        return longer[first] + name[len(first):]
    if re.fullmatch(r"c+\d*(x|y|z|h|s|t|p|u|r[xyz]|sx|swap)(dg)?", first):
        return first.upper() + name[len(first):]
    known = {"mcx", "mcp", "cp", "cu", "cu1", "cu3", "ch", "cy", "cs", "csdg", "csx", "ccz", "cswap", "qft", "iswap", "dcx",
             "ecr", "rxx", "ryy", "rzz", "rzx", "rccx", "sx", "sxdg"}
    return (first.upper() + name[len(first):] if first in known else name)[:40]


def spelled(name):
    """The app's font has no Greek letters."""
    import unicodedata
    word = lambda c: unicodedata.name(c, "").split(" ")[-1].lower() if "GREEK" in unicodedata.name(c, "") else c
    return "".join(map(word, name)).encode("ascii", "ignore").decode().strip("$\\ ")


class Drawing:
    """The gates found so far. A condition is a dict from a measured qubit to the bit it must have given."""

    def __init__(self, qubits):
        if qubits > MOST_QUBITS:
            raise Problem(f"This circuit has {qubits} qubits. QForge can draw up to {MOST_QUBITS}.")
        if qubits < 1:
            raise Problem("This circuit has no qubits.")
        self.qubits = max(qubits, 2)
        self.ops, self.blocks, self.knobs = [], {}, []
        self.used = set()

    def add(self, name, wires, params=(), block=-1, when=None):
        if name == "Barrier":
            self.ops += [{"gate": name, "qubit": w, "block": block, "params": []} for w in wires] if block < 0 else []
            return
        if len(self.ops) >= MOST_GATES:
            raise Problem(f"This circuit has more than {MOST_GATES} gates, which is too many to draw.")
        when = dict(when or {})
        if name == "Measure" and when:
            raise Problem("QForge can't draw a measurement that depends on another one.")
        self.used.update(wires)
        self.ops.append({"gate": name, "qubit": wires[0], "block": block, "params": list(params),
                         **({"qubit2": wires[1]} if len(wires) > 1 else {}), **({"qubit3": wires[2]} if len(wires) > 2 else {}),
                         **({"if": {str(q): bit for q, bit in when.items()}} if when else {})})

    def begin(self, name, parent):
        number = max(self.blocks, default=-1) + 1
        self.blocks[number] = {"name": tidy(name), "parent": parent}
        return number, len(self.ops)

    def end(self, mark):
        """Drops a block that holds a single gate, and one that only wraps another block."""
        number, first = mark
        ops, parent = self.ops[first:], self.blocks[number]["parent"]
        if len(ops) < 2:
            for op in ops:
                op["block"] = parent
            for n in [n for n in self.blocks if n >= number]:
                del self.blocks[n]
            return
        inner = [n for n, b in self.blocks.items() if b["parent"] == number]
        if len(inner) == 1 and all(op["block"] != number for op in ops):
            for op in ops:
                op["block"] = number if op["block"] == inner[0] else op["block"]
            for b in self.blocks.values():
                b["parent"] = number if b["parent"] == inner[0] else b["parent"]
            del self.blocks[inner[0]]

    def result(self):
        place = {n: i for i, n in enumerate(sorted(self.blocks))}
        place[-1] = -1
        values = {f"k{i}": k["value"] for i, k in enumerate(self.knobs)}
        ops = []
        for i, op in enumerate(self.ops):
            params = op.pop("params")
            formulas = [p if isinstance(p, str) else "" for p in params] + [""] * (3 - len(params))
            numbers = [work_out(p, values) if isinstance(p, str) else float(p) for p in params]
            if not all(map(math.isfinite, numbers)):
                raise Problem("One of the angles isn't a number.")
            ops.append({**op, "column": i, "block": place[op["block"]],
                        **{f"param{n + 1}": v for n, v in enumerate(numbers)}, **({"formulas": formulas} if any(formulas) else {})})
        blocks = [{"name": self.blocks[n]["name"], "parent": place[self.blocks[n]["parent"]]} for n in sorted(self.blocks)]
        return {"num_qubits": self.qubits, "operations": ops, "blocks": blocks, "knobs": self.knobs}


def work_out(formula, values):
    names = {n: getattr(math, n) for n in ("sin", "cos", "tan", "asin", "acos", "atan", "exp", "log", "sqrt", "pi")}
    return float(eval(formula, {"__builtins__": {}}, {**names, "abs": abs, "Abs": abs, **values}))


def choices(bits, test):
    """The ways a test on measured bits comes out true, using only the bits that matter."""
    bits = list(dict.fromkeys(bits))
    if len(bits) > 6:
        raise Problem("QForge can't draw a condition on more than 6 measurements.")
    true = {values for values in itertools.product((0, 1), repeat=len(bits)) if test(dict(zip(bits, values)))}
    for i in reversed(range(len(bits))):
        if {v[:i] + (1 - v[i],) + v[i + 1:] for v in true} == true:
            true = {v[:i] + v[i + 1:] for v in true}
            del bits[i]
    return [dict(zip(bits, values)) for values in sorted(true)]


def joined(a, b):
    """Both conditions at once, or None when they rule each other out."""
    return None if any(q in a and a[q] != bit for q, bit in b.items()) else {**a, **b}


def pick(found):
    for name in ("qc", "circuit", "circ"):
        if name in found:
            return name
    return list(found)[-1]


)PY",
                                    R"PY(QISKIT = {"id": "I", "h": "H", "x": "X", "y": "Y", "z": "Z", "s": "S", "sdg": "Sdg", "t": "T", "tdg": "Tdg", "rx": "Rx",
          "ry": "Ry", "rz": "Rz", "u": "U", "u3": "U", "cx": "CNOT", "cz": "CZ", "swap": "SWAP", "ccx": "CCX", "crx": "CRx",
          "cry": "CRy", "crz": "CRz"}


class QiskitReader:
    def __init__(self, circuit):
        from qiskit.circuit import Parameter
        self.drawing = Drawing(circuit.num_qubits)
        open_ones = list(circuit.parameters)
        if len(open_ones) > MOST_KNOBS:
            raise Problem(f"This circuit has {len(open_ones)} open parameters. QForge can show up to {MOST_KNOBS}.")
        self.drawing.knobs = [{"name": spelled(p.name) or f"p{i}", "value": START}
                              for i, p in enumerate(open_ones)]
        self.short = {p: Parameter(f"k{i}") for i, p in enumerate(open_ones)}
        self.written = {}  # classical bit to the qubit it was measured from

    def angle(self, value):
        used = getattr(value, "parameters", None)
        if not used:
            return float(value)
        missing = [p for p in used if p not in self.short]
        if missing:
            raise Problem(f"QForge can't follow the parameter {missing[0].name}.")
        formula = str(value.subs({p: self.short[p] for p in used}))
        trial = {p: 0.37 + 0.11 * i for i, p in enumerate(self.short)}
        try:
            exact = float(value.bind({p: trial[p] for p in used}))
            same = abs(work_out(formula, {self.short[p].name: v for p, v in trial.items()}) - exact) < 1e-7
        except Exception:
            same = False
        if not same:
            raise Problem("QForge can't follow one of the angle formulas. Use assign_parameters to give the parameters numbers.")
        return formula

    def value_of(self, target, bits, clbits):
        """A bit, register or expression, given the value of each measured qubit."""
        from qiskit.circuit import Clbit, ClassicalRegister
        from qiskit.circuit.classical import expr
        def bit(b):
            slot = clbits.get(b, b)
            return bits[self.written[slot]] if slot in self.written else 0
        def read(node):
            if isinstance(node, Clbit):
                return bit(node)
            if isinstance(node, ClassicalRegister):
                return sum(bit(b) << i for i, b in enumerate(node))
            if isinstance(node, expr.Var):
                return read(node.var)
            if isinstance(node, expr.Value):
                return int(node.value)
            if isinstance(node, expr.Cast):
                return read(node.operand)
            if isinstance(node, expr.Unary):
                v = read(node.operand)
                return int(not v) if node.op.name == "LOGIC_NOT" or node.type.__class__.__name__ == "Bool" else ~v & (1 << node.type.width) - 1
            if isinstance(node, expr.Binary):
                a, b = read(node.left), read(node.right)
                rules = {"BIT_AND": a & b, "BIT_OR": a | b, "BIT_XOR": a ^ b, "LOGIC_AND": a and b, "LOGIC_OR": a or b,
                         "EQUAL": a == b, "NOT_EQUAL": a != b, "LESS": a < b, "LESS_EQUAL": a <= b, "GREATER": a > b,
                         "GREATER_EQUAL": a >= b}
                if node.op.name in rules:
                    return int(rules[node.op.name])
            raise Problem("QForge can't draw this kind of condition.")
        return read(target)

    def condition(self, condition, clbits):
        """Splits a condition into the ways it holds and the ways it doesn't."""
        target, wanted = condition if isinstance(condition, tuple) else (condition, None)
        bits = set()
        class Watch(dict):
            def __missing__(self, q):
                bits.add(q)
                return 0
        self.value_of(target, Watch(), clbits)
        def test(values):
            got = self.value_of(target, values, clbits)
            return bool(got) if wanted is None else got == int(wanted)
        bits = sorted(bits)
        return choices(bits, test), choices(bits, lambda v: not test(v))

    def walk(self, circuit, qubits, clbits, block=-1, when=None):
        when = when or {}
        for item in circuit.data:
            wires = [qubits[q] for q in item.qubits]
            self.put(item.operation, wires, item.clbits, clbits, block, when)

    def put(self, op, wires, own_bits, clbits, block, when, nested=0):
        from qiskit import QuantumCircuit, transpile
        name, drawing = op.name, self.drawing
        if nested > 40:
            raise Problem(f"QForge can't draw {tidy(name)}.")
        inner_bits = lambda body: {b: clbits.get(o, o) for b, o in zip(body.clbits, own_bits)}
        inner = lambda body, to, now: self.walk(body, dict(zip(body.qubits, wires)), inner_bits(body), to, now)
        if name == "if_else":
            yes, no = self.condition(op.condition, clbits)
            for body, ways in zip(op.blocks, (yes, no)):
                for way in ways:
                    now = joined(when, way)
                    if now is not None:
                        inner(body, block, now)
            return
        if name == "for_loop":
            turns, variable, body = op.params
            for turn in turns:
                inner(body.assign_parameters({variable: turn}) if variable is not None and variable in body.parameters else body, block, when)
            return
        if name == "box":
            return inner(op.blocks[0], block, when)
        if name in ("while_loop", "switch_case", "break_loop", "continue_loop"):
            raise Problem("QForge can't draw while loops, switches or loops that stop early inside a circuit.")
        if name in ("delay", "global_phase", "gphase"):
            return
        if name == "barrier":
            return drawing.add("Barrier", wires, block=block)
        if name == "measure":
            drawing.add("Measure", wires, block=block, when=when)
            self.written[clbits.get(own_bits[0], own_bits[0])] = wires[0]
            return
        if name == "reset":
            if drawing.used.intersection(wires):
                raise Problem("QForge can't draw a reset of a qubit that was already used.")
            return  # a fresh qubit is already 0
        old = getattr(op, "condition", None)  # c_if, before Qiskit 2
        if old is not None:
            ways = [joined(when, way) for way in self.condition(old, clbits)[0]]
            op = op.to_mutable()
            op.condition = None
            for now in ways:
                if now is not None:
                    self.put(op, wires, own_bits, clbits, block, now, nested + 1)
            return
        standard = (getattr(op, "base_class", type(op)).__module__ or "").startswith("qiskit.")
        if standard and name in QISKIT and getattr(op, "ctrl_state", None) in (None, (1 << getattr(op, "num_ctrl_qubits", 0)) - 1):
            return drawing.add(QISKIT[name], wires, [self.angle(p) for p in op.params], block, when)
        if standard and name in ("p", "u1"):
            return drawing.add("U", wires, [0.0, 0.0, self.angle(op.params[0])], block, when)
        if standard and name == "u2":
            return drawing.add("U", wires, [math.pi / 2, *map(self.angle, op.params)], block, when)
        definition = getattr(op, "definition", None)
        if definition is None or name in ("sx", "sxdg"):
            alone = QuantumCircuit(len(wires))
            alone.append(op, range(len(wires)))
            definition = transpile(alone, basis_gates=["u"] if len(wires) == 1 else [*QISKIT, "p"], optimization_level=0)
        mark = drawing.begin(getattr(op, "label", None) or name, block)
        for item in definition.data:
            self.put(item.operation, [wires[definition.find_bit(q).index] for q in item.qubits],
                     [own_bits[definition.find_bit(b).index] for b in item.clbits], clbits, mark[0], when, nested + 1)
        drawing.end(mark)


def from_qiskit(space):
    from qiskit import QuantumCircuit
    found = {k: v for k, v in space.items() if isinstance(v, QuantumCircuit) and not k.startswith("_")}
    if not found:
        raise Problem("No circuit found. Make one with qc = QuantumCircuit(2).")
    name = pick(found)
    circuit = found[name]
    reader = QiskitReader(circuit)
    reader.walk(circuit, {q: i for i, q in enumerate(circuit.qubits)}, {})
    return reader.drawing, name, [k for k, v in found.items() if v is not circuit], ""
)PY",
                                    R"PY(
calls = []


def watch_pennylane():
    import pennylane as qml
    original = qml.QNode.__call__

    def call(self, *args, **kwargs):
        calls.append((self, args, kwargs))
        del calls[:-20]
        return original(self, *args, **kwargs)

    qml.QNode.__call__ = call


def from_pennylane(space):
    import pennylane as qml
    found = {k: v for k, v in space.items() if isinstance(v, qml.QNode) and not k.startswith("_")}
    if not found:
        raise Problem("No circuit found. Put @qml.qnode(dev) above a function that applies gates.")
    ran = [k for node, _, _ in calls for k, v in found.items() if v is node]
    name = ran[-1] if ran else pick(found)
    node = found[name]
    tries = [(a, k) for n, a, k in reversed(calls) if n is node]
    guessed = not tries
    if guessed:
        import numpy as np
        need = [p.name for p in inspect.signature(node.func).parameters.values()
                if p.default is p.empty and p.kind in (p.POSITIONAL_ONLY, p.POSITIONAL_OR_KEYWORD, p.KEYWORD_ONLY)]
        # Never called, so each input is tried as a number and as a list of numbers.
        shapes = itertools.islice(itertools.product((START, np.full(16, START)), repeat=len(need)), 16)
        tries = [((), dict(zip(need, values))) for values in shapes]
    problem = None
    for args, kwargs in tries:
        try:
            drawing, note = draw_node(qml, node, args, kwargs)
            return drawing, name, [k for k, v in found.items() if v is not node], note
        except Problem:
            raise
        except Exception as error:  # inside a gradient the angles aren't plain numbers
            problem = problem or error
    if guessed and need:
        raise Problem(f"{name} needs a value for {', '.join(need)}. Call it once, like {name}({', '.join(['...'] * len(need))}).")
    raise problem


def draw_node(qml, node, args, kwargs):
    import numpy as np
    plain = lambda v: np.array(qml.math.toarray(qml.math.unwrap([v])[0]), dtype=float)
    try:
        names = list(inspect.signature(node.func).bind(*args, **kwargs).arguments)
    except TypeError:
        names = []
    names += [f"input {i + 1}" for i in range(len(names), len(args))]
    # Every decimal number that goes in may become a slider.
    inputs, slots = {}, []
    for key, value in [*enumerate(args), *kwargs.items()]:
        try:
            array = plain(value)
        except Exception:
            continue
        if isinstance(value, (bool, int, str)) or np.asarray(value).dtype.kind != "f":
            continue
        inputs[key] = array
        label = names[key] if isinstance(key, int) else key
        slots += [(key, at, label + ("[" + ",".join(map(str, at)) + "]" if at else "")) for at in np.ndindex(array.shape)]

    def draw(values):
        use = {k: v.copy() for k, v in inputs.items()}
        for (key, at, _), v in zip(slots, values):
            use[key][at] = v
        use = {k: float(v) if v.ndim == 0 else v for k, v in use.items()}
        return Tape(qml, node, [use.get(i, a) for i, a in enumerate(args)], {k: use.get(k, v) for k, v in kwargs.items()})

    if not slots or len(slots) > 200:
        tape = Tape(qml, node, args, kwargs) if not slots else draw([inputs[k][at] for k, at, _ in slots])
        return tape.drawing, tape.note
    start = [float(inputs[k][at]) for k, at, _ in slots]
    tape = draw(start)
    flat = lambda t: [float(p) for op in t.drawing.ops for p in op["params"]]
    shape = lambda t: [(op["gate"], op["qubit"], op.get("qubit2"), op.get("qubit3"), len(op["params"])) for op in t.drawing.ops]
    base, form = flat(tape), shape(tape)

    # An angle that grows in step with an input gets a slider. Anything else stays a plain number.
    slopes, follow = [], []
    for i in range(len(slots)):
        try:
            a, b = (draw([v + (step if j == i else 0) for j, v in enumerate(start)]) for step in (0.0625, 0.4))
        except Exception:
            continue
        if shape(a) != form or shape(b) != form:
            continue
        slope = [(x - y) / 0.0625 for x, y in zip(flat(a), base)]
        if any(abs(s) > 1e-9 for s in slope) and all(abs(y + 0.4 * s - x) < 1e-7 for x, y, s in zip(flat(b), base, slope)):
            slopes.append([0 if abs(s) < 1e-9 else round(s, 9) for s in slope])
            follow.append(i)
    if not follow or len(follow) > MOST_KNOBS:
        return tape.drawing, tape.note
    moves = {i: 0.21 + 0.13 * n for n, i in enumerate(follow)}
    try:
        both = flat(draw([v + moves.get(j, 0) for j, v in enumerate(start)]))
    except Exception:
        both = []
    if len(both) != len(base) or any(abs(y + sum(s[n] * moves[i] for s, i in zip(slopes, follow)) - x) > 1e-6
                                     for n, (x, y) in enumerate(zip(both, base))):
        return tape.drawing, tape.note  # inputs multiply each other
    tape.drawing.knobs = [{"name": spelled(slots[i][2]), "value": start[i]} for i in follow]
    n = 0
    for op in tape.drawing.ops:
        for at in range(len(op["params"])):
            parts = [(s[n], f"k{k}") for k, s in enumerate(slopes) if s[n]]
            if parts:
                rest = base[n] - sum(s * start[follow[int(k[1:])]] for s, k in parts)
                op["params"][at] = " + ".join([*([repr(rest)] if abs(rest) > 1e-12 else []),
                                               *(k if s == 1 else f"({s!r})*{k}" for s, k in parts)])
            n += 1
    return tape.drawing, tape.note


PENNYLANE = {"Identity": "I", "Hadamard": "H", "PauliX": "X", "PauliY": "Y", "PauliZ": "Z", "S": "S", "T": "T",
             "Adjoint(S)": "Sdg", "Adjoint(T)": "Tdg", "RX": "Rx", "RY": "Ry", "RZ": "Rz", "U3": "U", "CNOT": "CNOT",
             "CZ": "CZ", "SWAP": "SWAP", "Toffoli": "CCX", "CRX": "CRx", "CRY": "CRy", "CRZ": "CRz"}


class Tape:
    def __init__(self, qml, node, args, kwargs):
        with qml.queuing.AnnotatedQueue() as queue:
            node.func(*args, **kwargs)
        tape = qml.tape.QuantumScript.from_queue(queue)
        self.note = ""
        if tape.batch_size:
            self.note = f"Showing the first of {tape.batch_size} inputs."
            tape = qml.transforms.broadcast_expand(tape)[0][0]
        labels = list(node.device.wires or [])
        labels += [w for w in tape.wires if w not in labels]
        if all(isinstance(w, int) and w >= 0 for w in labels):
            labels = list(range(max(labels, default=-1) + 1))
        self.qml, self.count = qml, len(labels)
        self.place = {w: i for i, w in enumerate(labels)}
        self.drawing = Drawing(len(labels))
        for op in tape.operations:
            self.add(op)

    def number(self, value):
        value = self.qml.math.toarray(self.qml.math.unwrap([value])[0])
        if value.size != 1:
            raise Problem("QForge can't draw this circuit for many inputs at once. Call it with single numbers.")
        return float(value.reshape(-1)[0])

    def add(self, op, block=-1, when=None, depth=0):
        qml, drawing = self.qml, self.drawing
        kind, wires = type(op).__name__, [self.place[w] for w in op.wires]
        if kind == "Conditional":
            sources = [self.place[m.wires[0]] for m in op.meas_val.measurements]
            ways = choices(sources, lambda bits: bool(op.meas_val.processing_fn(*(bits[q] for q in sources))))
            for way in ways:
                now = joined(when or {}, way)
                if now is not None:
                    self.add(op.base, block, now, depth + 1)
            return
        if "MidMeasure" in kind:
            if getattr(op, "reset", False) or getattr(op, "postselect", None) is not None:
                raise Problem("QForge can't draw a measurement with reset or postselect.")
            return drawing.add("Measure", wires, block=block, when=when)
        if op.name in ("GlobalPhase", "Snapshot", "WireCut") or (op.name == "Identity" and len(wires) != 1):
            return
        if op.name == "Barrier":
            return drawing.add("Barrier", wires or range(self.count), block=block)
        if op.name in PENNYLANE:
            return drawing.add(PENNYLANE[op.name], wires, [self.number(p) for p in op.parameters], block, when)
        if op.name == "PhaseShift":
            return drawing.add("U", wires, [0.0, 0.0, self.number(op.parameters[0])], block, when)
        if op.name == "Rot":
            first, middle, last = map(self.number, op.parameters)
            return drawing.add("U", wires, [middle, last, first], block, when)
        try:
            if depth > 60:
                raise RecursionError
            parts = op.decomposition()
        except Exception:
            if len(wires) != 1:
                raise Problem(f"QForge can't draw {op.name}.") from None
            parts = qml.ops.one_qubit_decomposition(qml.matrix(op), op.wires[0], rotations="ZYZ")
        mark = drawing.begin(op.name, block)
        for part in parts:
            self.add(part, mark[0], when, depth + 1)
        drawing.end(mark)


# Names people import, and what to install for them. Anything else is not offered, since a mistyped name could be
# somebody else's package.
PACKAGES = {"qiskit_aer": ["qiskit-aer"], "qiskit_algorithms": ["qiskit-algorithms"], "qiskit_ibm_runtime": ["qiskit-ibm-runtime"],
            "qiskit_machine_learning": ["qiskit-machine-learning"], "qiskit_optimization": ["qiskit-optimization"],
            "qiskit_nature": ["qiskit-nature"], "matplotlib": ["matplotlib", "pylatexenc"], "pylatexenc": ["pylatexenc"],
            "seaborn": ["seaborn"], "networkx": ["networkx"], "scipy": ["scipy"], "sympy": ["sympy"], "pandas": ["pandas"],
            "sklearn": ["scikit-learn"], "torch": ["torch"], "jax": ["jax"], "tqdm": ["tqdm"], "PIL": ["pillow"],
            "rustworkx": ["rustworkx"], "pennylane": ["pennylane"], "qiskit": ["qiskit"]}

# What changed in Qiskit, for code from older courses.
CHANGES = [
    (r"cannot import name '(Aer|AerSimulator)' from 'qiskit'|qiskit\.providers\.aer", "Aer is a separate package now. Write: from qiskit_aer import AerSimulator"),
    (r"cannot import name 'execute'", "execute was removed in Qiskit 1.0. Write: backend.run(transpile(qc, backend))"),
    (r"cannot import name 'BasicAer'", "BasicAer was removed in Qiskit 1.0. Write: from qiskit.providers.basic_provider import BasicSimulator"),
    (r"cannot import name 'IBMQ'", "IBMQ was replaced. Use the qiskit_ibm_runtime package."),
    (r"cannot import name '(Sampler|Estimator|BackendSampler|BackendEstimator)' from 'qiskit\.primitives'", r"\1 was removed in Qiskit 2.0. Use Statevector\1 instead."),
    (r"No module named 'qiskit\.(algorithms|opflow)|cannot import name 'opflow'", "This part left Qiskit in version 1.0. Use the qiskit_algorithms package and SparsePauliOp."),
    (r"No module named 'qiskit\.(utils\.QuantumInstance|extensions|test|ignis|aqua)", "This part was removed in Qiskit 1.0."),
    (r"no attribute 'c_if'", "c_if was removed in Qiskit 2.0. Write: with qc.if_test((bit, 1)): and put the gate on the next line, indented."),
    (r"no attribute 'bind_parameters'", "bind_parameters is now called assign_parameters."),
    (r"no attribute 'cnot'", "cnot is now called cx."),
    (r"no attribute 'toffoli'", "toffoli is now called ccx."),
    (r"no attribute 'fredkin'", "fredkin is now called cswap."),
    (r"no attribute '(mct|mcrx_)'", "mct is now called mcx."),
    (r"no attribute 'i'", "The identity gate is now called id."),
    (r"no attribute 'u1'", "u1 is now called p."),
    (r"no attribute 'u2'", "u2(a, b) is now u(pi/2, a, b)."),
    (r"no attribute 'u3'", "u3 is now called u."),
    (r"no attribute 'cu1'", "cu1 is now called cp."),
    (r"no attribute 'cu3'", "cu3 is now called cu, with a fourth angle of 0."),
    (r"no attribute 'qasm'", "Write: from qiskit import qasm2, then qasm2.dumps(qc)"),
]


def run():
    with open(code_path, encoding="utf-8") as file:
        source = file.read()
    if framework == "pennylane":
        watch_pennylane()
    space = {"__name__": "__main__"}
    try:
        exec(compile(source, SOURCE, "exec"), space)
    except SystemExit:
        pass
    drawing, name, others, note = (from_pennylane if framework == "pennylane" else from_qiskit)(space)
    module = sys.modules[framework]
    title = {"pennylane": "PennyLane", "qiskit": "Qiskit"}[framework]
    return {"circuit": drawing.result(), "name": name, "others": others[:4], "note": note, "version": f"{title} {module.__version__}"}


def explain(error):
    if isinstance(error, Problem):
        return {"error": str(error)}
    if isinstance(error, SyntaxError) and error.filename == SOURCE:
        return {"error": f"{type(error).__name__}: {error.msg}", "line": error.lineno or 0}
    lines = [frame.lineno for frame in traceback.extract_tb(error.__traceback__) if frame.filename == SOURCE]
    text = str(error).strip().splitlines()
    text = text[0] if text else ""
    line = {"line": lines[-1] if lines else 0}
    for pattern, advice in CHANGES if framework == "qiskit" else []:
        match = re.search(pattern, text)
        if match:
            return {"error": match.expand(advice), **line}
    wanted = None
    if isinstance(error, ModuleNotFoundError) and error.name:
        wanted = error.name.split(".")[0]
        if "." in error.name and wanted in sys.modules:
            wanted = None  # the package is there, only this part of it isn't
    elif type(error).__name__ == "MissingOptionalLibraryError":
        match = re.search(r"'([\w-]+)' library", text)
        wanted = match[1] if match else None
    if wanted:
        return {"error": f"{wanted} isn't installed.", "packages": PACKAGES.get(wanted, []), **line}
    return {"error": type(error).__name__ + (": " + text if text else ""), **line}


try:
    result = run()
except BaseException as error:
    result = explain(error)
sys.stdout.flush()
with open(result_path + ".part", "w", encoding="utf-8") as file:
    json.dump(result, file)
os.replace(result_path + ".part", result_path)
sys.stdout.flush()
os._exit(0)  # don't wait for threads the code left behind
)PY"};
}  // namespace runner
