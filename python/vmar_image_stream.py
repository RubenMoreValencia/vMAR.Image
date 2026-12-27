"""ctypes consumer for the installed vmar_image shared library. No game SDK required."""
import ctypes as C
import math

D = C.c_double
P = C.POINTER
S = C.c_size_t

class View(C.Structure):
    _fields_ = [("struct_size", S), ("data", P(C.c_uint8)), ("width", S),
                ("height", S), ("row_stride_bytes", S), ("byte_capacity", S),
                ("color", C.c_int)]

class TemporalState(C.Structure):
    _fields_ = [("struct_size", S), ("dim", S), ("previous", P(D)), ("ema", P(D)),
                ("last_time", D), ("time_constant", D), ("max_gap", D),
                ("initialized", C.c_int)]

class Multires(C.Structure):
    _fields_ = [("struct_size", S), ("pixels", P(D)), ("pixel_count", S),
                ("side", C.c_uint32), ("layout", C.c_int)]

def check(status):
    if status:
        raise ValueError(f"vMAR.Image status={status}")

class ImageStream:
    def __init__(self, library, dimension=112, tau=1.0, max_gap=5.0):
        if not 0 < dimension <= 1_000_000:
            raise ValueError("invalid feature dimension")
        self.lib = l = C.CDLL(str(library))
        l.vmar_image_resize_rgb8.argtypes = [P(View), C.c_uint32, C.c_int, P(D), S]
        l.vmar_image_resize_rgb8.restype = C.c_int
        l.vmar_image_multi_feature_dim.argtypes = [C.c_uint32, C.c_int, P(S)]
        l.vmar_image_multi_feature_dim.restype = C.c_int
        l.vmar_image_multi_extract.argtypes = [P(Multires), C.c_int, P(D), S]
        l.vmar_image_multi_extract.restype = C.c_int
        l.vmar_image_temporal_init.argtypes = [P(TemporalState), S, D, D, P(D), S]
        l.vmar_image_temporal_init.restype = C.c_int
        l.vmar_image_temporal_step.argtypes = [P(TemporalState), P(D), S, D, P(D), P(C.c_int)]
        l.vmar_image_temporal_step.restype = C.c_int
        l.vmar_image_temporal_reset.argtypes = [P(TemporalState)]
        l.vmar_image_temporal_reset.restype = None
        self.dimension = dimension
        self.storage = (D * (2 * dimension))()
        self.state = TemporalState()
        check(l.vmar_image_temporal_init(C.byref(self.state), dimension, tau,
                                        max_gap, self.storage, len(self.storage)))

    def extract(self, rgb_bytes, width, height, side=32, letterbox=True, bgr=False, stride=None):
        # The input copy owns its bytes for the duration of the native call.
        if side not in (16, 32, 128) or not 0 < width <= 1048576 or not 0 < height <= 1048576:
            raise ValueError("invalid dimensions")
        stride = width * 3 if stride is None else stride
        raw = bytes(rgb_bytes)
        if stride < width * 3 or len(raw) < (height - 1) * stride + width * 3:
            raise ValueError("short RGB buffer or stride")
        buf = (C.c_uint8 * len(raw)).from_buffer_copy(raw)
        view = View(C.sizeof(View), buf, width, height, stride, len(raw), 2 if bgr else 1)
        pixels = (D * (side * side * 3))()
        check(self.lib.vmar_image_resize_rgb8(C.byref(view), side, 2 if letterbox else 1,
                                             pixels, len(pixels)))
        dim = S()
        check(self.lib.vmar_image_multi_feature_dim(side, 12, C.byref(dim)))
        if dim.value != self.dimension:
            raise ValueError("schema dimension mismatch")
        out = (D * dim.value)()
        mv = Multires(C.sizeof(Multires), pixels, len(pixels), side, 2)
        check(self.lib.vmar_image_multi_extract(C.byref(mv), 12, out, len(out)))
        return list(out)

    def observe(self, features, timestamp):
        if len(features) != self.dimension or not math.isfinite(timestamp):
            raise ValueError("invalid observation")
        v = (D * self.dimension)(*features)
        change, restarted = D(), C.c_int()
        check(self.lib.vmar_image_temporal_step(C.byref(self.state), v, self.dimension,
                                               timestamp, C.byref(change), C.byref(restarted)))
        return {"change": change.value, "restarted": bool(restarted.value),
                "ema": list(self.state.ema[:self.dimension])}

    def reset(self):
        self.lib.vmar_image_temporal_reset(C.byref(self.state))

def validate_action(action, allowed):
    """allowed maps tool names to validators for the actual environment contract."""
    name, params = action
    if name not in allowed or not allowed[name](params):
        raise ValueError("action not allowed by environment")
    return name, params

class ChangeMonitor:
    """Descriptive two-window monitor. Alerts request review, never promote models."""
    def __init__(self, window, threshold, consecutive=2):
        from collections import deque
        if not isinstance(window, int) or window < 2 or not isinstance(consecutive, int) or consecutive < 1:
            raise ValueError("invalid window or consecutive count")
        if not math.isfinite(threshold) or threshold <= 0:
            raise ValueError("invalid threshold")
        self.window = window
        self.threshold = threshold
        self.consecutive = consecutive
        self.values = deque(maxlen=2 * window)
        self.hits = 0
        self.latched = False
        self.schema = None

    def reset(self):
        self.values.clear()
        self.hits = 0
        self.latched = False
        self.schema = None

    def observe(self, value, schema):
        if not isinstance(schema, str) or not schema or not math.isfinite(value):
            raise ValueError("invalid measurement or schema")
        if self.schema is not None and schema != self.schema:
            raise ValueError("schema changed; reset monitor explicitly")
        self.schema = schema
        self.values.append(float(value))
        if len(self.values) < 2 * self.window:
            return {"ready": False, "difference": None, "review": False}
        values = list(self.values)
        old = math.fsum(values[:self.window]) / self.window
        new = math.fsum(values[self.window:]) / self.window
        difference = new - old
        if abs(difference) < self.threshold / 2:
            self.latched = False
            self.hits = 0
        elif abs(difference) >= self.threshold:
            self.hits += 1
        else:
            self.hits = 0
        review = self.hits >= self.consecutive and not self.latched
        if review:
            self.latched = True
        return {"ready": True, "difference": difference, "review": review}
