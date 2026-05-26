import os
import requests
from telegram import Update
from telegram.ext import Application, CommandHandler, ContextTypes
from dotenv import load_dotenv

# Загружаем переменные из .env файла
load_dotenv()

TOKEN = os.getenv('BOT_TOKEN')
FLASK_URL = os.getenv('FLASK_URL', 'http://172.20.10.2:5000') 

if not TOKEN:
    raise ValueError("BOT_TOKEN не найден!")

async def start(update: Update, context: ContextTypes.DEFAULT_TYPE):
    await update.message.reply_text("Bot ready")

async def open_barrier(update: Update, context: ContextTypes.DEFAULT_TYPE):
    try:
        r = requests.post(f"{FLASK_URL}/telegram/open", timeout=5)

        if r.status_code == 200:
            await update.message.reply_text("OPEN sent to system")
        else:
            await update.message.reply_text("Server error")

    except Exception as e:
        await update.message.reply_text(str(e))

async def status(update: Update, context: ContextTypes.DEFAULT_TYPE):
    try:
        r = requests.get(f"{FLASK_URL}/", timeout=5)
        await update.message.reply_text(r.text)
    except Exception as e:
        await update.message.reply_text(f"Error getting status: {str(e)}")

def main():
    app = Application.builder().token(TOKEN).build()

    app.add_handler(CommandHandler("start", start))
    app.add_handler(CommandHandler("open", open_barrier))
    app.add_handler(CommandHandler("status", status))

    print("Bot started")
    app.run_polling()

if __name__ == "__main__":
    main()
