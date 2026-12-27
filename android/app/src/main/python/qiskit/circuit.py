"""Minimal QuantumCircuit used by QForgeSession.exportQiskit() output."""


class QuantumCircuit:
    def __init__(self, num_qubits, *args, **kwargs):
        if hasattr(num_qubits, "size"):
            num_qubits = int(num_qubits.size)
        self.num_qubits = int(num_qubits)
        self.ops = []
        self._column = 0

    def _add(self, gate, qubit, qubit2=-1, qubit3=-1, param1=0.0, param2=0.0, param3=0.0):
        op = {
            "gate": gate,
            "column": self._column,
            "qubit": int(qubit),
        }
        if qubit2 >= 0:
            op["qubit2"] = int(qubit2)
        if qubit3 >= 0:
            op["qubit3"] = int(qubit3)
        if param1:
            op["param1"] = float(param1)
        if param2:
            op["param2"] = float(param2)
        if param3:
            op["param3"] = float(param3)
        self.ops.append(op)
        self._column += 1
        return self

    def id(self, q):
        return self._add("I", q)

    def h(self, q):
        return self._add("H", q)

    def x(self, q):
        return self._add("X", q)

    def y(self, q):
        return self._add("Y", q)

    def z(self, q):
        return self._add("Z", q)

    def s(self, q):
        return self._add("S", q)

    def t(self, q):
        return self._add("T", q)

    def sdg(self, q):
        return self._add("Sdg", q)

    def tdg(self, q):
        return self._add("Tdg", q)

    def rx(self, theta, q):
        return self._add("Rx", q, param1=theta)

    def ry(self, theta, q):
        return self._add("Ry", q, param1=theta)

    def rz(self, theta, q):
        return self._add("Rz", q, param1=theta)

    def u(self, theta, phi, lam, q):
        return self._add("U", q, param1=theta, param2=phi, param3=lam)

    def cx(self, control, target):
        return self._add("CNOT", control, qubit2=target)

    def cnot(self, control, target):
        return self.cx(control, target)

    def cz(self, control, target):
        return self._add("CZ", control, qubit2=target)

    def swap(self, a, b):
        return self._add("SWAP", a, qubit2=b)

    def ccx(self, c1, c2, target):
        return self._add("CCX", c1, qubit2=c2, qubit3=target)

    def crx(self, theta, control, target):
        return self._add("CRx", control, qubit2=target, param1=theta)

    def cry(self, theta, control, target):
        return self._add("CRy", control, qubit2=target, param1=theta)

    def crz(self, theta, control, target):
        return self._add("CRz", control, qubit2=target, param1=theta)

    def barrier(self, *qubits):
        if not qubits:
            qubits = range(self.num_qubits)
        for q in qubits:
            self._add("Barrier", q)
        return self

    def measure(self, qubit, _clbit=None):
        return self._add("Measure", qubit)

    def to_qforge_json(self):
        import json

        return json.dumps(
            {"version": 1, "num_qubits": self.num_qubits, "operations": self.ops}
        )
