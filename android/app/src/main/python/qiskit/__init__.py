"""QForge stand-in for the Qiskit API the desktop code bridge understands."""

from .circuit import QuantumCircuit


class _MissingBackend:
    def __init__(self, name):
        self._name = name

    def get_backend(self, *args, **kwargs):
        raise RuntimeError(
            f"{self._name} is not available on Android. "
            "Use the QForge Run button; it applies the circuit to the on-device simulator."
        )

    def __getattr__(self, name):
        raise RuntimeError(
            f"{self._name} is not available on Android. "
            "Code that needs Aer or IBM Runtime cannot run on the phone."
        )


Aer = _MissingBackend("Qiskit Aer")
BasicAer = Aer


def execute(*args, **kwargs):
    raise RuntimeError(
        "qiskit.execute / Aer backends are not available on Android. "
        "Use the QForge Run button with the on-device simulator."
    )


__all__ = ["QuantumCircuit", "Aer", "BasicAer", "execute"]
