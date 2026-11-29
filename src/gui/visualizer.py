import json
import os
import shutil
import sys
from collections import defaultdict
from pathlib import Path
import graphviz


def _ensure_graphviz_in_path() -> None:
    """Garante que o executável 'dot' do Graphviz esteja acessível no PATH."""
    if shutil.which("dot"):
        return

    if sys.platform.startswith("win"):
        candidates = [
            Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "Graphviz" / "bin",
            Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Graphviz" / "bin",
            Path(os.environ.get("LOCALAPPDATA", "")) / "Programs" / "Graphviz" / "bin",
            Path(r"C:\Graphviz\bin"),
        ]
        exe_name = "dot.exe"
    else:
        candidates = [
            Path("/opt/homebrew/bin"),
            Path("/usr/local/bin"),
            Path("/opt/local/bin"),
            Path("/usr/bin"),
        ]
        exe_name = "dot"

    for bin_dir in candidates:
        if (bin_dir / exe_name).exists():
            os.environ["PATH"] = f"{bin_dir}{os.pathsep}{os.environ.get('PATH', '')}"
            return


def load_automaton_data(json_path: str) -> dict:
    """Lê e retorna o dicionário completo do arquivo JSON."""
    with open(json_path, "r", encoding="utf-8") as f:
        return json.load(f)


def get_available_automata_keys(json_path: str) -> list[str]:
    """Retorna as chaves de autômatos disponíveis no JSON (ex: automato1, automato2)."""
    data = load_automaton_data(json_path)
    return [key for key, value in data.items() if isinstance(value, dict)]


def build_standard_automaton_json(af_data: dict) -> dict:
    """Monta a estrutura JSON no padrão oficial de entrada para um autômato."""
    raw_iniciais = af_data.get("estados-iniciais", af_data.get("estado-inicial", ""))
    if isinstance(raw_iniciais, list):
        iniciais_list = [str(e) for e in raw_iniciais if str(e)]
    elif isinstance(raw_iniciais, str) and raw_iniciais.strip():
        iniciais_list = [raw_iniciais.strip()]
    else:
        iniciais_list = []

    transicoes_padrao = []
    for transicao in af_data.get("transicoes", []):
        if len(transicao) < 3:
            continue
        origem = str(transicao[0])
        destino = str(transicao[1])
        simbolo = str(transicao[2])
        if simbolo in {"λ", "lambda", ""}:
            simbolo = "&"
        transicoes_padrao.append([origem, destino, simbolo])

    automato_exportado: dict = {
        "alfabeto": [str(s) for s in af_data.get("alfabeto", [])],
        "estados": [str(e) for e in af_data.get("estados", [])],
    }

    if len(iniciais_list) > 1:
        automato_exportado["estados-iniciais"] = iniciais_list
    else:
        automato_exportado["estado-inicial"] = iniciais_list[0] if iniciais_list else ""

    automato_exportado["estados-finais"] = [str(e) for e in af_data.get("estados-finais", [])]
    automato_exportado["transicoes"] = transicoes_padrao

    if "descricao" in af_data and str(af_data["descricao"]).strip():
        automato_exportado["descricao"] = str(af_data["descricao"]).strip()

    return {"automato1": automato_exportado}


def export_automaton_to_json(
    source_json_path: str,
    dest_json_path: str,
    automaton_key: str = "automato1",
) -> str:
    """Exporta o autômato selecionado para um arquivo .json no padrão de entrada."""
    data = load_automaton_data(source_json_path)

    if automaton_key not in data:
        raise KeyError(f"Chave '{automaton_key}' não encontrada no JSON.")

    payload = build_standard_automaton_json(data[automaton_key])

    dest_path = Path(dest_json_path)
    dest_path.parent.mkdir(parents=True, exist_ok=True)
    with dest_path.open("w", encoding="utf-8") as f:
        json.dump(payload, f, indent=2, ensure_ascii=False)

    return str(dest_path)


def render_automaton_to_image(
    json_path: str,
    output_image_path: str,
    automaton_key: str = "automato1",
    dark_mode: bool = True,
) -> str:
    """Gera uma imagem (PNG/SVG/PDF) do autômato contido no arquivo JSON."""
    _ensure_graphviz_in_path()

    data = load_automaton_data(json_path)

    if automaton_key not in data:
        raise KeyError(f"Chave '{automaton_key}' não encontrada no JSON.")

    af_data = data[automaton_key]
    out_path = Path(output_image_path)
    img_format = out_path.suffix.lstrip(".").lower() or "png"

    bg_color = "#1e1e1e" if dark_mode else "white"
    fg_color = "#f2f2f2" if dark_mode else "#1a1a1a"
    node_fill = "#2b2b2b" if dark_mode else "#f8fafc"
    final_border = "#3b8ed0" if dark_mode else "#1f6aa5"

    dot = graphviz.Digraph(
        comment=af_data.get("descricao", "Autômato"),
        format=img_format,
    )
    dot.attr(
        rankdir="LR",
        bgcolor=bg_color,
        dpi="150",
        pad="0.3",
        nodesep="0.5",
        ranksep="0.7",
    )
    dot.attr(
        "node",
        fontname="Segoe UI, Arial",
        fontsize="12",
        style="filled",
        fillcolor=node_fill,
        color=fg_color,
        fontcolor=fg_color,
    )
    dot.attr(
        "edge",
        fontname="Segoe UI, Arial",
        fontsize="11",
        color=fg_color,
        fontcolor=fg_color,
    )

    estados_finais = set(af_data.get("estados-finais", []))

    raw_iniciais = af_data.get("estados-iniciais", af_data.get("estado-inicial", []))
    if isinstance(raw_iniciais, str):
        estados_iniciais = [raw_iniciais] if raw_iniciais else []
    elif isinstance(raw_iniciais, list):
        estados_iniciais = [str(e) for e in raw_iniciais if e]
    else:
        estados_iniciais = []

    for estado in af_data.get("estados", []):
        is_final = estado in estados_finais
        shape = "doublecircle" if is_final else "circle"
        border = final_border if is_final else fg_color
        dot.node(estado, estado, shape=shape, color=border, penwidth="2" if is_final else "1.4")

    for idx, estado_ini in enumerate(estados_iniciais):
        ghost_id = f"__start_{idx}"
        dot.node(ghost_id, "", shape="none", width="0", height="0", style="")
        dot.edge(ghost_id, estado_ini)

    grouped_edges: dict[tuple[str, str], list[str]] = defaultdict(list)
    for transicao in af_data.get("transicoes", []):
        if len(transicao) < 3:
            continue
        origem, destino, simbolo = transicao[0], transicao[1], transicao[2]
        label_simbolo = "λ" if simbolo in ["&", "lambda", ""] else str(simbolo)
        if label_simbolo not in grouped_edges[(origem, destino)]:
            grouped_edges[(origem, destino)].append(label_simbolo)

    for (origem, destino), simbolos in grouped_edges.items():
        dot.edge(origem, destino, label=f" {', '.join(simbolos)} ")

    out_path.parent.mkdir(parents=True, exist_ok=True)
    rendered_path = dot.render(
        filename=out_path.stem,
        directory=str(out_path.parent),
        cleanup=True,
    )
    return rendered_path