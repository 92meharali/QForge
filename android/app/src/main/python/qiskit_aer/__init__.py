"""Stub for `import qiskit_aer` — Aer is not packaged on Android."""


class AerSimulator:
    def __init__(self, *args, **kwargs):
        raise RuntimeError(
            "Qiskit Aer is not available on Android. "
            "Use the QForge Run button with the on-device simulator."
        )


class Aer:
    @staticmethod
    def get_backend(*args, **kwargs):
        raise RuntimeError(
            "Qiskit Aer is not available on Android. "
            "Use the QForge Run button with the on-device simulator."
        )
