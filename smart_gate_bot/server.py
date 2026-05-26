from flask import Flask, request, jsonify

app = Flask(__name__)

state = {
    "pending_open": False
}

@app.route("/")
def home():
    return jsonify(state)

# Telegram - команда открыть
@app.route("/telegram/open", methods=["POST"])
def telegram_open():
    state["pending_open"] = True
    return jsonify({"ok": True})

# ESP - проверка команды
@app.route("/esp/command", methods=["GET"])
def esp_command():

    if state["pending_open"]:
        state["pending_open"] = False
        return jsonify({"cmd": "OPEN"})

    return jsonify({"cmd": "NONE"})


if __name__ == "__main__":
    app.run(host="0.0.0.0", port=5000)
