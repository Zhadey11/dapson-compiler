#!/bin/sh
# Pone el logo de Dapson como icono de los archivos .dap (Linux Mint)
cd "$(dirname "$0")" || exit 1

mkdir -p "$HOME/.local/share/mime/packages"
cp dapson.xml "$HOME/.local/share/mime/packages/dapson.xml"
update-mime-database "$HOME/.local/share/mime"

for tam in 48 256; do
  carpeta="$HOME/.local/share/icons/hicolor/${tam}x${tam}/mimetypes"
  mkdir -p "$carpeta"
  cp "dapson_$tam.png" "$carpeta/text-x-dapson.png"
done
gtk-update-icon-cache -f -t "$HOME/.local/share/icons/hicolor" 2>/dev/null

# se reinicia el explorador de archivos para que muestre el icono
nemo -q 2>/dev/null
echo "Listo: los archivos .dap ahora tienen el logo de Dapson."
