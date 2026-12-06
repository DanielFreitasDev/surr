"""Prova que o surr_common.py monta o mesmo pedido que o surr.

Sobe um servidor falso no formato OpenAI, roda o `surr-probe-llm --eval` de
verdade contra ele (perfil ollama) e compara, caso a caso, a mensagem de
sistema e a do usuário recebidas com as que o surr_common.py monta.

    python3 -I tools/finetune/check_prompts.py [conjunto.json ...]

Sai 0 se todos os pedidos forem idênticos, 1 se algum diferir.
"""
import http.server
import json
import pathlib
import subprocess
import sys
import threading

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import surr_comum as sc  # noqa: E402

recebidos = []


class Falso(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        corpo = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        recebidos.append(corpo["messages"])
        user = corpo["messages"][-1]["content"]
        # Devolve a própria fala, para a sonda seguir sem esperar.
        texto = user.split("\n", 1)[1].rsplit("\n", 1)[0] or "x"
        resposta = {"choices": [{"message": {"role": "assistant", "content": texto}, "finish_reason": "stop"}]}
        dados = json.dumps(resposta).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(dados)))
        self.end_headers()
        self.wfile.write(dados)

    def log_message(self, *a):
        pass


def main():
    conjuntos = sys.argv[1:] or [str(sc.RAIZ / "tools/eval" / n) for n in
                                 ("dictation.json", "post-processing.json", "dictation-dev.json", "dictation-test.json")]
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Falso)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    base = "http://127.0.0.1:%d/v1" % srv.server_address[1]
    tabela = sc.prompts()
    erros = total = 0
    for conj in conjuntos:
        if not pathlib.Path(conj).exists():
            print("pulado (não existe):", conj)
            continue
        recebidos.clear()
        subprocess.run([str(sc.RAIZ / "build-dev/bin/surr-probe-llm"), "--provider", "ollama", "--base", base,
                        "--model", "falso", "--eval", conj, "--timeout", "30"],
                       check=True, capture_output=True, env={"PATH": "/usr/bin:/bin", "HOME": "/nonexistent",
                                                             "DBUS_SESSION_BUS_ADDRESS": "unix:path=/nonexistent"})
        casos = sc.load_cases(conj)
        if len(recebidos) != len(casos):
            print("%s: %d pedidos para %d casos" % (conj, len(recebidos), len(casos)))
            erros += 1
            continue
        for caso, msgs in zip(casos, recebidos):
            total += 1
            esperado = sc.case_messages(caso, tabela)
            if [m["content"] for m in msgs] != [m["content"] for m in esperado]:
                erros += 1
                print("DIFERENTE:", pathlib.Path(conj).name, caso["id"])
    srv.shutdown()
    print("%d pedidos conferidos, %d diferentes" % (total, erros))
    return 1 if erros else 0


if __name__ == "__main__":
    sys.exit(main())
