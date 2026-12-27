"""QForge stand-in for the PennyLane calls QForgeSession.exportPennyLane() emits."""

_recorded = []
_wires_hint = 2


def _as_list(wires):
    if wires is None:
        return [0]
    if isinstance(wires, (list, tuple)):
        return [int(w) for w in wires]
    return [int(wires)]


def _record(kind, wires, param1=0.0, param2=0.0, param3=0.0):
    qs = _as_list(wires)
    op = {"gate": kind, "qubit": qs[0]}
    if len(qs) > 1:
        op["qubit2"] = qs[1]
    if len(qs) > 2:
        op["qubit3"] = qs[2]
    if param1:
        op["param1"] = float(param1)
    if param2:
        op["param2"] = float(param2)
    if param3:
        op["param3"] = float(param3)
    _recorded.append(op)


def reset_tape():
    _recorded.clear()


def recorded_ops():
    return list(_recorded)


def device(name="default.qubit", wires=2, **kwargs):
    lowered = str(name).lower()
    if "aer" in lowered or "ibm" in lowered or "qiskit" in lowered:
        raise RuntimeError(
            f"PennyLane device {name!r} is not available on Android. "
            "Use qml.device('default.qubit', wires=n) with the QForge simulator."
        )
    global _wires_hint
    _wires_hint = int(wires) if not isinstance(wires, (list, tuple)) else len(wires)
    return {"name": name, "wires": _wires_hint}


def qnode(dev=None, **kwargs):
    def decorator(fn):
        def wrapped(*args, **kw):
            reset_tape()
            fn(*args, **kw)
            return recorded_ops()

        return wrapped

    return decorator


def Identity(wires=None):
    _record("I", wires)


def Hadamard(wires=None):
    _record("H", wires)


def PauliX(wires=None):
    _record("X", wires)


def PauliY(wires=None):
    _record("Y", wires)


def PauliZ(wires=None):
    _record("Z", wires)


def S(wires=None):
    _record("S", wires)


def T(wires=None):
    _record("T", wires)


def RX(theta, wires=None):
    _record("Rx", wires, param1=theta)


def RY(theta, wires=None):
    _record("Ry", wires, param1=theta)


def RZ(theta, wires=None):
    _record("Rz", wires, param1=theta)


def U3(theta, phi, lam, wires=None):
    _record("U", wires, param1=theta, param2=phi, param3=lam)


def CNOT(wires=None):
    _record("CNOT", wires)


def CZ(wires=None):
    _record("CZ", wires)


def SWAP(wires=None):
    _record("SWAP", wires)


def Toffoli(wires=None):
    _record("CCX", wires)


def CRX(theta, wires=None):
    _record("CRx", wires, param1=theta)


def CRY(theta, wires=None):
    _record("CRy", wires, param1=theta)


def CRZ(theta, wires=None):
    _record("CRz", wires, param1=theta)


def Barrier(wires=None):
    _record("Barrier", wires)


def measure(wires):
    _record("Measure", wires)


def adjoint(op):
    mapping = {
        S: "Sdg",
        T: "Tdg",
        Hadamard: "H",
        PauliX: "X",
        PauliY: "Y",
        PauliZ: "Z",
    }

    def wrapped(wires=None, **kwargs):
        kind = mapping.get(op, "Sdg")
        _record(kind, wires)

    return wrapped


def to_qforge_json():
    import json

    n = _wires_hint
    ops = []
    for i, op in enumerate(_recorded):
        row = dict(op)
        row["column"] = i
        n = max(n, row["qubit"] + 1, row.get("qubit2", -1) + 1, row.get("qubit3", -1) + 1)
        ops.append(row)
    return json.dumps({"version": 1, "num_qubits": max(n, 2), "operations": ops})
