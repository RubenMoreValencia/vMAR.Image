"""vMAR.Image boundary policy adapter. Native C owns decision arithmetic."""
from ctypes import (Structure, POINTER, CDLL, c_double, c_size_t, c_uint32,
                    c_ubyte, c_int, byref)
from dataclasses import dataclass
from enum import IntEnum

class Action(IntEnum):
    ACCEPT = 1
    DEFER = 2
    REJECT = 3

class State(IntEnum):
    SUPPORTED = 1
    AMBIGUOUS = 2
    DISTANT = 3
    INSUFFICIENT = 4
    CONFLICT = 5

@dataclass(frozen=True)
class Policy:
    accept_radius: float
    reject_radius: float
    min_separation: float
    max_ratio: float
    allow_cautious: bool = False

B09_FROZEN = Policy(1.5, 3.0, .01, .95, True)

class _Row(Structure):
    _fields_ = [('class_id', c_uint32), ('distance', c_double), ('score', c_double)]

class _Evidence(Structure):
    _fields_ = [('struct_size', c_size_t), ('class_count', c_size_t),
                ('candidate_id', c_uint32), ('nearest_id', c_uint32),
                ('second_id', c_uint32), ('nearest_distance', c_double),
                ('second_distance', c_double), ('separation', c_double),
                ('ratio', c_double), ('has_second', c_ubyte), ('has_ratio', c_ubyte),
                ('nearest_tied', c_ubyte), ('calibrated', c_ubyte)]

class _Policy(Structure):
    _fields_ = [('accept_radius', c_double), ('reject_radius', c_double),
                ('min_separation', c_double), ('max_ratio', c_double),
                ('allow_cautious', c_ubyte)]

class _Result(Structure):
    _fields_ = [('action', c_int), ('state', c_int), ('candidate', c_uint32),
                ('accepted', c_uint32), ('cautious', c_ubyte),
                ('normalized_distance', c_double), ('has_normalized_distance', c_ubyte)]

@dataclass(frozen=True)
class Decision:
    action: Action
    state: State
    candidate: int
    accepted: int | None
    cautious: bool
    normalized_distance: float | None

class Boundary:
    """Load an explicitly supplied library built from the experimental C sources."""
    def __init__(self, library_path):
        self.lib = CDLL(str(library_path))
        self.lib.vmar_image_boundary_evidence_build.argtypes = [POINTER(_Row), c_size_t, c_uint32, c_ubyte, POINTER(_Evidence)]
        self.lib.vmar_image_boundary_evidence_build.restype = c_int
        self.lib.vmar_image_boundary_decide.argtypes = [POINTER(_Evidence), c_double, POINTER(_Policy), POINTER(_Result)]
        self.lib.vmar_image_boundary_decide.restype = c_int

    def decide(self, rows, candidate, radius, policy=B09_FROZEN, calibrated=True):
        """rows are (positive class id, native distance, native finite score).
        radius must come from the same model/calibration as the nearest class.
        Scores are not interpreted as probabilities.
        """
        rows = list(rows)
        if not rows or any(not isinstance(r[0], int) or not 0 < r[0] < 2**32 for r in rows):
            raise ValueError('Se requieren identificadores uint32 positivos')
        if not isinstance(candidate, int) or not 0 < candidate < 2**32:
            raise ValueError('Candidato fuera de rango')
        if not isinstance(calibrated, bool) or not isinstance(policy.allow_cautious, bool):
            raise ValueError('Se requieren indicadores booleanos')
        data = (_Row * len(rows))(*(_Row(*r) for r in rows))
        e = _Evidence(struct_size=__import__('ctypes').sizeof(_Evidence))
        status = self.lib.vmar_image_boundary_evidence_build(data, len(rows), candidate, calibrated, byref(e))
        if status:
            raise ValueError(f'ib_evidence_build: estado {status}')
        p = _Policy(policy.accept_radius, policy.reject_radius, policy.min_separation,
                    policy.max_ratio, policy.allow_cautious)
        r = _Result()
        status = self.lib.vmar_image_boundary_decide(byref(e), radius, byref(p), byref(r))
        if status:
            raise ValueError(f'ib_decide: estado {status}')
        return Decision(Action(r.action), State(r.state), r.candidate,
                        r.accepted or None, bool(r.cautious),
                        r.normalized_distance if r.has_normalized_distance else None)

class _NativePolicy(Structure):
    _fields_ = [('struct_size', c_size_t), ('temperature', c_double),
                ('score_quantile', c_double), ('margin_quantile', c_double),
                ('radius_quantile', c_double), ('lambda_', c_double),
                ('min_correct', c_size_t), ('allow_cautious', c_ubyte)]

@dataclass(frozen=True)
class NativePolicy:
    temperature: float
    score_quantile: float
    margin_quantile: float
    radius_quantile: float
    lambda_: float
    min_correct: int
    allow_cautious: bool

class NativePresets:
    """Read native presets from an installed vMAR.Image library."""
    def __init__(self, library_path):
        self.lib = CDLL(str(library_path))
        self.lib.vmar_image_policy_preset.argtypes = [__import__('ctypes').c_char_p, POINTER(_NativePolicy)]
        self.lib.vmar_image_policy_preset.restype = c_int

    def get(self, name):
        p = _NativePolicy(struct_size=__import__('ctypes').sizeof(_NativePolicy))
        status = self.lib.vmar_image_policy_preset(name.encode('ascii'), byref(p))
        if status:
            raise ValueError(f'vmar_image_policy_preset: estado {status}')
        return NativePolicy(p.temperature, p.score_quantile, p.margin_quantile,
                            p.radius_quantile, p.lambda_, p.min_correct, bool(p.allow_cautious))
