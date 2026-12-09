"""Read the literal table format emitted by the pinned version of Tiled."""
import ast
import re

TOKEN = re.compile(r'\s*(?:(?P<string>"(?:\\.|[^"\\])*")|(?P<number>-?\d+(?:\.\d+)?)|'
                   r'(?P<word>[A-Za-z_]\w*)|(?P<symbol>[{},=\[\]]))')


def read_export(path):
    source = path.read_text(encoding="utf-8").strip()
    tokens = []
    pos = 0
    while pos < len(source):
        match = TOKEN.match(source, pos)
        if not match:
            raise ValueError(f"{path}: unexpected token at offset {pos}")
        tokens.append(match.group(match.lastgroup))
        pos = match.end()
    pos = 0

    def take(expected=None):
        nonlocal pos
        token = tokens[pos]
        pos += 1
        if expected is not None and token != expected:
            raise ValueError(f"{path}: expected {expected}, found {token}")
        return token

    def value():
        token = take()
        if token.startswith('"'):
            return ast.literal_eval(token)
        if token in ("true", "false"):
            return token == "true"
        if token != "{":
            return float(token) if "." in token else int(token)
        fields, entries = {}, []
        while tokens[pos] != "}":
            if tokens[pos] == "[":
                take("[")
                key = value()
                take("]")
                take("=")
                fields[key] = value()
            elif tokens[pos + 1] == "=":
                key = take()
                take("=")
                fields[key] = value()
            else:
                entries.append(value())
            if tokens[pos] != "}":
                take(",")
        take("}")
        if fields and entries:
            raise ValueError(f"{path}: mixed table")
        return fields or entries

    take("return")
    result = value()
    if pos != len(tokens):
        raise ValueError(f"{path}: trailing tokens")
    return result
