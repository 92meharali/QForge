"""Execute user Qiskit/PennyLane text against the QForge JNI session."""

import io
import json
import sys
import traceback


def _capture_exec(source, namespace):
    buf = io.StringIO()
    old_out, old_err = sys.stdout, sys.stderr
    sys.stdout = buf
    sys.stderr = buf
    try:
        exec(compile(source, "<qforge>", "exec"), namespace, namespace)
        return buf.getvalue(), None
    except Exception:
        return buf.getvalue(), traceback.format_exc()
    finally:
        sys.stdout = old_out
        sys.stderr = old_err


def _apply_json(session, circuit_json):
    session.importJson(circuit_json)
    session.run()
    return session.stateJson()


def run(source, dialect, session):
    """Run user code. `session` is a Java QForgeSession."""
    dialect = (dialect or "qiskit").lower()
    source = source or ""

    if dialect == "qiskit":
        import qiskit
        from qiskit.circuit import QuantumCircuit

        ns = {"QuantumCircuit": QuantumCircuit, "qiskit": qiskit}
        stdout, err = _capture_exec(source, ns)
        if err:
            return json.dumps({"ok": False, "stdout": stdout, "error": err})
        qc = ns.get("qc")
        if qc is None:
            for value in ns.values():
                if isinstance(value, QuantumCircuit):
                    qc = value
                    break
        if qc is None:
            return json.dumps(
                {
                    "ok": False,
                    "stdout": stdout,
                    "error": "No QuantumCircuit found. Assign one to `qc` or leave a circuit in the namespace.",
                }
            )
        state = _apply_json(session, qc.to_qforge_json())
        return json.dumps({"ok": True, "stdout": stdout, "state": state, "dialect": "qiskit"})

    if dialect in ("pennylane", "penny"):
        import pennylane as qml

        qml.reset_tape()
        ns = {"qml": qml, "pennylane": qml}
        stdout, err = _capture_exec(source, ns)
        if err:
            return json.dumps({"ok": False, "stdout": stdout, "error": err})
        circuit_fn = ns.get("circuit")
        if callable(circuit_fn):
            qml.reset_tape()
            circuit_fn()
        if not qml.recorded_ops():
            return json.dumps(
                {
                    "ok": False,
                    "stdout": stdout,
                    "error": "No PennyLane operations recorded. Define `circuit()` using qml.* gates.",
                }
            )
        state = _apply_json(session, qml.to_qforge_json())
        return json.dumps({"ok": True, "stdout": stdout, "state": state, "dialect": "pennylane"})

    return json.dumps({"ok": False, "error": "dialect must be qiskit or pennylane"})
