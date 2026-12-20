.pragma library

function num(value, digits) {
    var v = Number(value)
    if (!isFinite(v))
        return "—"
    var d = digits === undefined ? 0 : digits
    return v.toFixed(d).replace(".", ",")
}

function field(object, name, fallback) {
    if (!object || object[name] === undefined || object[name] === null)
        return fallback
    return object[name]
}

function ratio(value, total) {
    var v = Number(value)
    var t = Number(total)
    if (!isFinite(v) || !isFinite(t) || t <= 0)
        return 0
    return Math.max(0, Math.min(1, v / t))
}
