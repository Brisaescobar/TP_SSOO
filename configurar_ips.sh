#!/usr/bin/env bash
# Cambia las IPs de los .config de todos los módulos al momento del deploy.
#
# Claves que modifica (solo si existen en el archivo):
#   IP_PLANIFICADOR  -> core
#   IP_PLACA         -> core, planificador
#   IP_STORAGE       -> planificador
#
# Uso:
#   ./configurar_ips.sh -p <ip_planificador> -l <ip_placa> -s <ip_storage> [-d <dir>] [-n]
#
#   -p  IP de la VM del Planificador
#   -l  IP de la VM de la Placa
#   -s  IP de la VM del Storage
#   -d  Directorio raíz donde buscar los *.config (default: directorio actual)
#   -n  Dry-run: muestra qué cambiaría sin tocar nada
#
# Ejemplo (desde la raíz del repo del TP):
#   ./configurar_ips.sh -p 192.168.1.10 -l 192.168.1.11 -s 192.168.1.12

set -euo pipefail

IP_PLANIFICADOR="" ; IP_PLACA="" ; IP_STORAGE="" ; DIR="." ; DRY=0

uso() { sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'; exit 1; }

while getopts "p:l:s:d:nh" opt; do
  case $opt in
    p) IP_PLANIFICADOR="$OPTARG" ;;
    l) IP_PLACA="$OPTARG" ;;
    s) IP_STORAGE="$OPTARG" ;;
    d) DIR="$OPTARG" ;;
    n) DRY=1 ;;
    *) uso ;;
  esac
done

[[ -z "$IP_PLANIFICADOR$IP_PLACA$IP_STORAGE" ]] && { echo "Falta al menos una IP."; uso; }

valida_ip() {
  [[ -z "$1" ]] && return 0
  [[ "$1" =~ ^([0-9]{1,3}\.){3}[0-9]{1,3}$ ]] || { echo "IP inválida: $1"; exit 1; }
  IFS=. read -r a b c d <<<"$1"
  for o in $a $b $c $d; do (( o <= 255 )) || { echo "IP inválida: $1"; exit 1; }; done
}
valida_ip "$IP_PLANIFICADOR"; valida_ip "$IP_PLACA"; valida_ip "$IP_STORAGE"

[[ -d "$DIR" ]] || { echo "No existe el directorio: $DIR"; exit 1; }

cambiar() { # archivo clave valor
  local f="$1" k="$2" v="$3"
  [[ -z "$v" ]] && return 0
  grep -q "^${k}=" "$f" || return 0
  local actual; actual=$(grep -m1 "^${k}=" "$f" | cut -d= -f2- | tr -d '\r')
  [[ "$actual" == "$v" ]] && return 0
  echo "  ${f}: ${k} ${actual} -> ${v}"
  (( DRY )) || sed -i "s|^${k}=.*|${k}=${v}|" "$f"
}

total=0
while IFS= read -r -d '' f; do
  cambiar "$f" IP_PLANIFICADOR "$IP_PLANIFICADOR"
  cambiar "$f" IP_PLACA        "$IP_PLACA"
  cambiar "$f" IP_STORAGE      "$IP_STORAGE"
  total=$((total+1))
done < <(find "$DIR" -type f -name '*.config' -not -path '*/.git/*' -print0)

echo "Archivos .config revisados: $total$( ((DRY)) && echo ' (dry-run, no se modificó nada)')"
