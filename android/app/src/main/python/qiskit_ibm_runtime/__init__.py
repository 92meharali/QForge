"""Stub for IBM Runtime — not available on the phone."""


class QiskitRuntimeService:
    def __init__(self, *args, **kwargs):
        raise RuntimeError(
            "IBM Runtime is not available on Android. "
            "Use the QForge on-device simulator instead of cloud backends."
        )


class Sampler:
    def __init__(self, *args, **kwargs):
        raise RuntimeError(
            "IBM Runtime Sampler is not available on Android. "
            "Use the QForge on-device simulator."
        )


class Estimator:
    def __init__(self, *args, **kwargs):
        raise RuntimeError(
            "IBM Runtime Estimator is not available on Android. "
            "Use the QForge on-device simulator."
        )
