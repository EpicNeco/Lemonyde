#!/usr/bin/env bash

set -euo pipefail

if [[ -z "${BASH_VERSION:-}" ]]; then
  echo "Error: this script requires bash. Run with: bash install.sh" >&2
  exit 1
fi

: "${HOME:?"HOME is not set — cannot determine install locations."}"

REPO_URL="${LEMONYDE_REPO:-https://github.com/epicneco/lemonyde.git}"
REF="${LEMONYDE_REF:-}"

INSTALL_DIR="${LEMONYDE_INSTALL_DIR:-${HOME}/.local/share/lemonyde}"
BIN_DIR="${LEMONYDE_BIN_DIR:-${HOME}/.local/bin}"
DESKTOP_DIR="${LEMONYDE_DESKTOP_DIR:-${HOME}/.local/share/applications}"
ICON_DIR="${LEMONYDE_ICON_DIR:-${HOME}/.local/share/icons/hicolor/scalable/apps}"

AUTO_DEPS="${LEMONYDE_NO_DEPS:+0}"
AUTO_DEPS="${AUTO_DEPS:-1}"
AUTO_RUST="${LEMONYDE_NO_RUST:+0}"
AUTO_RUST="${AUTO_RUST:-1}"
AUTO_FLATPAK="${LEMONYDE_NO_FLATPAK:+0}"
AUTO_FLATPAK="${AUTO_FLATPAK:-1}"
INSTALL_MOCKTAIL_PROMPT=1
INTERACTIVE=0
SRC_DIR_OVERRIDE="${LEMONYDE_SRC_DIR:-}"

if [[ -n "${LEMONYDE_NO_MOCKTAIL:-}" || -n "${LEMONYDE_NO_SOBER:-}" ]]; then
  INSTALL_MOCKTAIL_PROMPT=0
fi

usage() {
  cat <<'USAGE'
Usage: install.sh [options]

Fully automated by default — just run it, no flags needed.
  curl -fsSL https://raw.githubusercontent.com/epicneco/lemonyde/main/install.sh | bash

Options:
  -y, --yes        Accepted for backwards compatibility (automation is now
                   the default, so this is a no-op)
  -i, --interactive
                   Ask before each install step instead of just doing it
  --no-mocktail    Don't auto-install Mocktail at the end (Flatpak or native)
                   (alias: --no-sober)
  --no-deps        Don't auto-install Qt 6/CMake build packages (fail if missing)
  --no-rust        Accepted for backwards compatibility (Rust is no longer used)
  --no-flatpak     Don't auto-install Flatpak (used only when Mocktail
                   isn't already installed natively)
  --repo URL       Git repo to clone when no local checkout is found
  --ref REF        Branch/tag to clone (default: repo default branch)
  -h, --help       Show this help
Env:
  LEMONYDE_REPO, LEMONYDE_REF, LEMONYDE_SRC_DIR, LEMONYDE_INSTALL_DIR,
  LEMONYDE_BIN_DIR, LEMONYDE_DESKTOP_DIR, LEMONYDE_ICON_DIR,
  LEMONYDE_NO_MOCKTAIL=1, LEMONYDE_NO_DEPS=1, LEMONYDE_NO_RUST=1,
  LEMONYDE_NO_FLATPAK=1
USAGE
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    -y|--yes) shift ;; 
    -i|--interactive) INTERACTIVE=1; shift ;;
    --no-mocktail|--no-sober) INSTALL_MOCKTAIL_PROMPT=0; shift ;;
    --no-deps) AUTO_DEPS=0; shift ;;
    --no-rust) AUTO_RUST=0; shift ;;
    --no-flatpak) AUTO_FLATPAK=0; shift ;;
    --repo) REPO_URL="${2:?--repo needs a URL}"; shift 2 ;;
    --ref) REF="${2:?--ref needs a value}"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    --) shift; break ;;
    -*) echo "Unknown option: $1 (see --help)" >&2; exit 1 ;;
    *) break ;;
  esac
done

c_green() { printf '\033[1;32m%s\033[0m\n' "$1"; }
c_yellow() { printf '\033[1;33m%s\033[0m\n' "$1"; }
c_blue() { printf '\033[1;34m%s\033[0m\n' "$1"; }
c_red() { printf '\033[1;31m%s\033[0m' "$1" >&2; }
die() { c_red "$1"; echo; exit "${2:-1}"; }
info() { printf '%s\n' "$1"; }


ask() {
  local prompt="$1" def="${2:-N}" reply=""
  if [[ "${INTERACTIVE}" != "1" ]]; then
    return 0
  fi
  if { exec 3<>/dev/tty; } 2>/dev/null; then
    printf '%s [y/N] ' "${prompt}" >&3 || true
    IFS= read -r reply <&3 || reply="${def}"
    exec 3>&- 3<&- || true
    [[ "${reply:-$def}" =~ ^[Yy]$ ]]
  else
    return 1
  fi
}

need_cmd() {
  command -v "$1" >/dev/null 2>&1
}


# Find and set an available root command (sudo, doas, etc.)
find_root_cmd() {
  # Check common privilege escalation commands in order of preference
  for cmd in sudo doas opendoas sudo-rs; do
    if need_cmd "$cmd"; then
      echo "$cmd"
      return 0
    fi
  done
  return 1
}

SUDO=""
if [[ "${EUID:-$(id -u)}" -eq 0 ]]; then
  SUDO=""
else
  if ROOT_CMD="$(find_root_cmd)"; then
    SUDO="$ROOT_CMD"
  else
    c_yellow "Warning: not running as root and no privilege escalation command found."
    c_yellow "Checked for: sudo, doas, opendoas, sudo-rs"
    c_yellow "System package installs will fail. Re-run as root, install one of the above, or install dependencies manually (see --help output on failure)."
  fi
fi

sed_escape_replacement() {
  # Escape \, &, and | (our sed delimiter) for use in a replacement string.
  printf '%s' "$1" | sed -e 's/[\\&|]/\\&/g'
}

# Print the detected package manager: apt, dnf, yum, pacman, zypper, apk, xbps, eopkg, or "".
detect_pkg_mgr() {
  if need_cmd apt-get; then echo "apt";
  elif need_cmd dnf; then echo "dnf";
  elif need_cmd yum; then echo "yum";
  elif need_cmd pacman; then echo "pacman";
  elif need_cmd zypper; then echo "zypper";
  elif need_cmd apk; then echo "apk";
  elif need_cmd xbps-install; then echo "xbps";
  elif need_cmd eopkg; then echo "eopkg";
  else echo "";
  fi
}

pkg_install() {
  local mgr
  mgr="$(detect_pkg_mgr)"
  case "${mgr}" in
    apt)
      ${SUDO:+$SUDO }apt-get update && ${SUDO:+$SUDO }apt-get install -y "$@"
      ;;
    dnf)
      ${SUDO:+$SUDO }dnf install -y "$@"
      ;;
    yum)
      ${SUDO:+$SUDO }yum install -y "$@"
      ;;
    pacman)
      ${SUDO:+$SUDO }pacman -S --needed --noconfirm "$@"
      ;;
    zypper)
      ${SUDO:+$SUDO }zypper install -y "$@"
      ;;
    apk)
      ${SUDO:+$SUDO }apk add "$@"
      ;;
    xbps)
      ${SUDO:+$SUDO }xbps-install -Sy "$@"
      ;;
    eopkg)
      ${SUDO:+$SUDO }eopkg install -y "$@"
      ;;
    *)
      return 1
      ;;
  esac
}

print_manual_deps() {
  echo "Install them for your distro, then re-run this script (or re-run with automation):"
  echo
  echo "  Debian/Ubuntu:  sudo apt-get install qt6-base-dev libqt6svg6-dev cmake ninja-build build-essential pkg-config curl git flatpak"
  echo "  Fedora/RHEL:    sudo dnf install qt6-qtbase-devel qt6-qtsvg-devel cmake ninja-build gcc gcc-c++ make pkg-config curl git flatpak"
  echo "  Arch/CachyOS:   sudo pacman -S --needed qt6-base qt6-svg cmake ninja base-devel pkg-config curl git flatpak"
  echo "  openSUSE:       sudo zypper install qt6-base-devel qt6-svg-devel cmake ninja patterns-devel-base-devel_basis pkg-config curl git flatpak"
  echo "  Alpine:         sudo apk add qt6-qtbase-dev qt6-qtsvg-dev cmake ninja build-base pkgconfig curl git flatpak"
  echo "  Void:           sudo xbps-install -Sy qt6-base-devel qt6-svg-devel cmake ninja base-devel pkg-config curl git flatpak"
  echo
}


deps_for() {
  local kind="$1" mgr="$2"
  case "${mgr}" in
    apt)
      case "${kind}" in
        dev) echo "qt6-base-dev libqt6svg6-dev cmake ninja-build build-essential pkg-config" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
    dnf|yum)
      case "${kind}" in
        dev) echo "qt6-qtbase-devel qt6-qtsvg-devel cmake ninja-build gcc gcc-c++ make pkg-config" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
    pacman)
      case "${kind}" in
        dev) echo "qt6-base qt6-svg cmake ninja base-devel pkg-config" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
    zypper)
      case "${kind}" in
        dev) echo "qt6-base-devel qt6-svg-devel cmake ninja patterns-devel-base-devel_basis pkg-config" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
    apk)
      case "${kind}" in
        dev) echo "qt6-qtbase-dev qt6-qtsvg-dev cmake ninja build-base pkgconfig" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
    xbps)
      case "${kind}" in
        dev) echo "qt6-base-devel qt6-svg-devel cmake ninja base-devel pkg-config" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
    eopkg)
      case "${kind}" in
        dev) echo "qt6-base-devel qt6-svg-devel cmake ninja system.devel pkg-config" ;;
        git) echo "git" ;;
        curl) echo "curl ca-certificates" ;;
        flatpak) echo "flatpak" ;;
      esac
      ;;
  esac
}


ensure_pkg() {
  local kind="$1" desc="$2" mgr pkgs
  mgr="$(detect_pkg_mgr)"
  
  pkgs=($(deps_for "${kind}" "${mgr}"))
  if [[ "${#pkgs[@]}" -eq 0 ]]; then
    die "Unrecognized package manager — please install ${desc} manually, then re-run."
  fi
  if [[ "${INTERACTIVE}" == "1" ]]; then
    ask "Install ${desc} now (${pkgs[*]})?" || die "Cannot continue without ${desc}."
  else
    c_blue "→ Installing ${desc} (${pkgs[*]})…"
  fi
  pkg_install "${pkgs[@]}" || die "Failed to install ${desc}. Try manually, then re-run."
}


try_install_pkg() {
  local kind="$1" desc="$2" mgr pkgs
  mgr="$(detect_pkg_mgr)"

  pkgs=($(deps_for "${kind}" "${mgr}"))
  if [[ "${#pkgs[@]}" -eq 0 ]]; then
    c_yellow "Warning: unrecognized package manager — install ${desc} manually; see https://flatpak.org/setup/."
    return 1
  fi
  if [[ "${INTERACTIVE}" == "1" ]]; then
    ask "Install ${desc} now (${pkgs[*]})?" || { c_yellow "Skipping ${desc} install."; return 1; }
  else
    c_blue "→ Installing ${desc} (${pkgs[*]})…"
  fi
  if pkg_install "${pkgs[@]}"; then
    return 0
  else
    c_yellow "Warning: could not install ${desc}."
    return 1
  fi
}
echo -e "\033[33m


	██╗      ████████╗██╗     ██╗  ████╗  ██╗     ██╗██╗     ██╗██████╗  ████████╗
	██║      ██╔═════╝████╗ ████║██╔═══██╗████╗   ██║╚═██╗ ██╔═╝██╔═══██╗██╔═════╝
	██║      ██████╗  ██╔═██╔═██║██║   ██║██╔═██╗ ██║  ╚═██╔═╝  ██║   ██║██████╗  
	██║      ██╔═══╝  ██║ ╚═╝ ██║██║   ██║██║ ╚═████║    ██║    ██║   ██║██╔═══╝  
	████████╗████████╗██║     ██║╚═████╔═╝██║   ╚═██║    ██║    ██████╔═╝████████╗
	╚═══════╝╚═══════╝╚═╝     ╚═╝  ╚═══╝  ╚═╝     ╚═╝    ╚═╝    ╚═════╝  ╚═══════╝
                                                                              
                                                                                                                                  
\033[0m"

# 0. Resolve sources: prefer a local checkout, otherwise clone.
SRC_DIR=""
WORKDIR=""
cleanup() {
  if [[ -n "${WORKDIR}" && -d "${WORKDIR}" ]]; then
    rm -rf "${WORKDIR}"
  fi
}
trap cleanup EXIT

if [[ -n "${SRC_DIR_OVERRIDE}" ]]; then
  SRC_DIR="${SRC_DIR_OVERRIDE}"
else
  SCRIPT_SOURCE="${BASH_SOURCE[0]:-$0}"
  CANDIDATE_DIR=""
  if [[ -f "${SCRIPT_SOURCE}" ]] && [[ "${SCRIPT_SOURCE}" != /dev/fd/* ]] && [[ "${SCRIPT_SOURCE}" != /proc/self/fd/* ]]; then
    CANDIDATE_DIR="$(cd "$(dirname "${SCRIPT_SOURCE}")" && pwd)"
  fi
  if [[ -n "${CANDIDATE_DIR}" && -f "${CANDIDATE_DIR}/CMakeLists.txt" ]]; then
    SRC_DIR="${CANDIDATE_DIR}"
  else
    # Piped via curl, or script shipped without sources: clone the repo.
    if [[ -z "${REPO_URL}" ]]; then
      die "No local sources found and no repo URL configured. Set --repo or LEMONYDE_REPO."
    fi
    if ! need_cmd git; then
      if [[ "${AUTO_DEPS}" == "1" ]]; then
        c_yellow "git not found — installing it automatically…"
        ensure_pkg git "git"
      else
        die "git not found (needed to download Lemonyde). Install git and re-run, or clone ${REPO_URL} manually. (--no-deps disables auto-install)"
      fi
    fi
    need_cmd git || die "git still not found after install attempt."
    WORKDIR="$(mktemp -d -t lemonyde-install.XXXXXX)"
    echo "No local sources detected — cloning ${REPO_URL}…"
    if [[ -n "${REF}" ]]; then
      git clone --depth 1 --branch "${REF}" "${REPO_URL}" "${WORKDIR}/lemonyde"
    else
      git clone --depth 1 "${REPO_URL}" "${WORKDIR}/lemonyde"
    fi
    SRC_DIR="${WORKDIR}/lemonyde"
  fi
fi

# Resolve the CMake project (the Qt UI is built from the repo root).
MANIFEST_DIR=""
if [[ -f "${SRC_DIR}/CMakeLists.txt" ]]; then
  MANIFEST_DIR="${SRC_DIR}"
else
  die "CMakeLists.txt not found in ${SRC_DIR} (repo layout unexpected)."
fi
info "Using CMake project: ${MANIFEST_DIR}"

# Resolve .desktop file (root, then AppDir/ — where it currently lives).
DESKTOP_SRC=""
for _cand in "${SRC_DIR}/lemonyde.desktop" "${SRC_DIR}/AppDir/lemonyde.desktop"; do
  if [[ -f "${_cand}" ]]; then DESKTOP_SRC="${_cand}"; break; fi
done
[[ -n "${DESKTOP_SRC}" ]] || die "lemonyde.desktop not found in ${SRC_DIR} (checked ./lemonyde.desktop and ./AppDir/lemonyde.desktop)."

ASSETS_DIR="${SRC_DIR}/assets"
[[ -d "${ASSETS_DIR}" ]] || die "assets/ directory not found in ${SRC_DIR}."
[[ -f "${ASSETS_DIR}/lemonyde.svg" ]] || die "assets/lemonyde.svg not found in ${SRC_DIR}."

# 1. Qt 6 + CMake toolchain (needed to build) — auto-install.
qt6_present() {
  if need_cmd qmake6; then
    return 0
  fi
  if need_cmd pkg-config && pkg-config --exists Qt6Widgets Qt6Svg Qt6Concurrent 2>/dev/null; then
    return 0
  fi
  if need_cmd cmake; then
    local probe="${WORKDIR:-${TMPDIR:-/tmp}}/lemonyde-qt-probe"
    mkdir -p "${probe}"
    cat > "${probe}/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.21)
project(qtprobe LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Widgets Svg Concurrent)
CMAKE
    if cmake -S "${probe}" -B "${probe}/build" >/dev/null 2>&1; then
      rm -rf "${probe}"
      return 0
    fi
    rm -rf "${probe}"
  fi
  return 1
}

missing_pkgs=()
need_cmd cmake || missing_pkgs+=("cmake")
need_cmd pkg-config || missing_pkgs+=("pkg-config")
qt6_present || missing_pkgs+=("qt6 Widgets/Svg dev files")

if [[ "${#missing_pkgs[@]}" -gt 0 ]]; then
  if [[ "${AUTO_DEPS}" != "1" ]]; then
    c_yellow "Missing build dependencies: ${missing_pkgs[*]}"
    print_manual_deps
    die "Cannot continue without Qt 6/CMake build dependencies. (--no-deps disables auto-install)"
  fi
  c_yellow "Missing build dependencies: ${missing_pkgs[*]} — installing automatically…"
  ensure_pkg dev "Qt 6/CMake build dependencies"
  need_cmd cmake || die "cmake still missing after install."
  qt6_present || die "Qt 6 dev files still missing after install."
  c_green "Build dependencies satisfied."
else
  info "Found Qt 6 + CMake."
fi

# 3. Flatpak + Flathub (only needed when Mocktail comes from Flatpak) —
#    auto-install unless the user already has a native Mocktail package
#    (distro repo / AUR — a `mocktail` binary on PATH) or --no-flatpak.
# Detect which runtime is installed (prefer Nightcap if available)
RUNTIME="mocktail"
if need_cmd flatpak && flatpak info io.github.CoderDayton.nightcap >/dev/null 2>&1; then
  MOCKTAIL_FLAVOR="flatpak"
  RUNTIME="nightcap"
elif need_cmd flatpak && flatpak info space.bigrat.mocktail >/dev/null 2>&1; then
  MOCKTAIL_FLAVOR="flatpak"
  RUNTIME="mocktail"
elif need_cmd mocktail; then
  MOCKTAIL_FLAVOR="native"
  # Check if nightcap package is installed
  if need_cmd pacman && pacman -Q nightcap >/dev/null 2>&1; then
    RUNTIME="nightcap"
  elif need_cmd rpm && rpm -q nightcap >/dev/null 2>&1; then
    RUNTIME="nightcap"
  elif need_cmd dpkg && dpkg -l nightcap >/dev/null 2>&1; then
    RUNTIME="nightcap"
  fi
fi

if [[ "${MOCKTAIL_FLAVOR}" == "native" ]]; then
  if [[ "${RUNTIME}" == "nightcap" ]]; then
    info "Detected native Nightcap package ($(command -v mocktail)) — Flatpak setup not needed."
  else
    info "Detected native Mocktail package ($(command -v mocktail)) — Flatpak setup not needed."
  fi
elif ! need_cmd flatpak; then
  if [[ "${AUTO_FLATPAK}" != "1" ]]; then
    c_yellow "Flatpak isn't installed (auto-install disabled via --no-flatpak)."
    c_yellow "Lemonyde can still open, but it can't install/launch the Flatpak build of Mocktail."
    echo "See https://flatpak.org/setup/ for instructions for your distro."
  else
    c_yellow "Flatpak isn't installed — installing automatically…"
    if try_install_pkg flatpak "Flatpak"; then
      c_green "Flatpak installed."
    else
      c_yellow "Lemonyde can still open, but it can't install/launch the Flatpak build of Mocktail."
      echo "See https://flatpak.org/setup/ for instructions for your distro."
    fi
  fi
fi
if [[ "${MOCKTAIL_FLAVOR}" != "native" ]] && need_cmd flatpak; then
  if ! flatpak remote-list 2>/dev/null | grep -qi '^flathub[[:space:]]'; then
    c_yellow "Adding the Flathub remote (needed to install Mocktail)…"
    flatpak remote-add --if-not-exists --user flathub https://dl.flathub.org/repo/flathub.flatpakrepo \
      || c_yellow "Warning: could not add the Flathub remote. You can add it later; see https://flatpak.org/setup/."
  fi
fi

# 4. Build with CMake/Ninja (or Make if Ninja is unavailable).
echo "Building Lemonyde (release, this can take a couple of minutes)…"
BUILD_DIR="${MANIFEST_DIR}/build"
CMAKE_GENERATOR_ARGS=()
if need_cmd ninja; then
  CMAKE_GENERATOR_ARGS=(-G Ninja)
fi
cmake -S "${MANIFEST_DIR}" -B "${BUILD_DIR}" "${CMAKE_GENERATOR_ARGS[@]}" -DCMAKE_BUILD_TYPE=Release
cmake --build "${BUILD_DIR}" --parallel

BIN_SRC="${BUILD_DIR}/lemonyde"
[[ -x "${BIN_SRC}" || -f "${BIN_SRC}" ]] || die "Build finished but ${BIN_SRC} is missing."

# 5. Install files (the Qt theme and SVGs are compiled into the binary).
echo "Installing Lemonyde to ${INSTALL_DIR}"
mkdir -p "${INSTALL_DIR}" "${BIN_DIR}" "${DESKTOP_DIR}" "${ICON_DIR}"
cp -f "${BIN_SRC}" "${INSTALL_DIR}/lemonyde-bin"
chmod +x "${INSTALL_DIR}/lemonyde-bin"
cp -f "${ASSETS_DIR}/lemonyde.svg" "${ICON_DIR}/lemonyde.svg"

printf '#!/usr/bin/env bash\nexec "%s" "$@"\n' "${INSTALL_DIR}/lemonyde-bin" > "${BIN_DIR}/lemonyde"
chmod +x "${BIN_DIR}/lemonyde"

esc_exec="$(sed_escape_replacement "${BIN_DIR}/lemonyde")"
esc_icon="$(sed_escape_replacement "${ICON_DIR}/lemonyde.svg")"
sed "s|^Exec=.*|Exec=${esc_exec}|; s|^Icon=.*|Icon=${esc_icon}|" \
  "${DESKTOP_SRC}" > "${DESKTOP_DIR}/lemonyde.desktop"
chmod +x "${DESKTOP_DIR}/lemonyde.desktop"
if need_cmd update-desktop-database; then
  update-desktop-database "${DESKTOP_DIR}" >/dev/null 2>&1 || true
fi
if need_cmd gtk-update-icon-cache; then
  gtk-update-icon-cache -f -t "${HOME}/.local/share/icons/hicolor" >/dev/null 2>&1 || true
fi

c_green "Done!"
echo
# 6. Mocktail itself — auto-install, no prompt (unless --no-mocktail).
#    Respects whichever flavor the user already has (flatpak or native) and
#    picks a sensible route when neither is installed.
mocktail_native_install() {
  # Prefer an AUR helper on Arch-likes — Mocktail lives in the AUR there.
  local helper=""
  if need_cmd paru; then helper="paru"
  elif need_cmd yay; then helper="yay"
  fi
  if [[ -n "${helper}" ]]; then
    "${helper}" -S --needed --noconfirm mocktail
    return $?
  fi
  pkg_install mocktail
}

nightcap_native_install() {
  # Prefer an AUR helper on Arch-likes — Nightcap lives in the AUR there.
  local helper=""
  if need_cmd paru; then helper="paru"
  elif need_cmd yay; then helper="yay"
  fi
  if [[ -n "${helper}" ]]; then
    "${helper}" -S --needed --noconfirm nightcap
    return $?
  fi
  pkg_install nightcap
}

if [[ "${INSTALL_MOCKTAIL_PROMPT}" != "1" ]]; then
  info "Skipping Mocktail install (--no-mocktail)."
elif [[ "${MOCKTAIL_FLAVOR}" == "flatpak" ]]; then
  if [[ "${RUNTIME}" == "nightcap" ]]; then
    info "Nightcap is already installed (Flatpak: io.github.CoderDayton.nightcap)."
  else
    info "Mocktail is already installed (Flatpak: space.bigrat.mocktail)."
  fi
elif [[ "${MOCKTAIL_FLAVOR}" == "native" ]]; then
  if [[ "${RUNTIME}" == "nightcap" ]]; then
    info "Nightcap is already installed (native package: $(command -v mocktail))."
  else
    info "Mocktail is already installed (native package: $(command -v mocktail))."
  fi
elif need_cmd flatpak; then
  # No runtime anywhere, but Flatpak is available — offer Mocktail or Nightcap.
  if [[ "${INTERACTIVE}" == "1" ]]; then
    if ask "No runtime installed — install Nightcap (Mocktail fork with extra fixes) via Flathub?"; then
      flatpak install --user -y https://coderdayton.github.io/nightcap/nightcap.flatpakref \
        || c_yellow "Warning: Nightcap install failed. You can install it later with: flatpak install --user https://coderdayton.github.io/nightcap/nightcap.flatpakref"
    elif ask "Install Mocktail via Flathub instead?"; then
      flatpak install --user -y flathub space.bigrat.mocktail \
        || c_yellow "Warning: Mocktail install failed. You can install it later with: flatpak install --user -y flathub space.bigrat.mocktail"
    fi
  else
    c_blue "→ Installing Nightcap via Flathub (automatic)…"
    flatpak install --user -y https://coderdayton.github.io/nightcap/nightcap.flatpakref \
      || c_yellow "Warning: Nightcap install failed. Trying Mocktail…" \
      && flatpak install --user -y flathub space.bigrat.mocktail \
      || c_yellow "Warning: Mocktail install failed. You can install it later with: flatpak install --user -y flathub space.bigrat.mocktail"
  fi
else
  # No Flatpak — try the distro's package manager for a native build.
  MGR="$(detect_pkg_mgr)"
  if [[ -z "${MGR}" ]] && ! need_cmd paru && ! need_cmd yay; then
    c_yellow "No Flatpak and no supported package manager found — install Mocktail manually."
  else
    if [[ "${INTERACTIVE}" == "1" ]]; then
      if ask "Flatpak isn't available — install Nightcap natively via your package manager?"; then
        nightcap_native_install \
          || c_yellow "Warning: native Nightcap install failed (it may not exist in your repos — e.g. the AUR needs paru/yay)."
      elif ask "Install Mocktail natively instead?"; then
        mocktail_native_install \
          || c_yellow "Warning: native Mocktail install failed (it may not exist in your repos — e.g. the AUR needs paru/yay)."
      fi
    else
      c_blue "→ Installing Nightcap natively (automatic)…"
      nightcap_native_install \
        || c_yellow "Warning: native Nightcap install failed. Trying Mocktail…" \
        && mocktail_native_install \
        || c_yellow "Warning: native Mocktail install failed (it may not exist in your repos — e.g. the AUR needs paru/yay)."
    fi
  fi
fi

case ":${PATH:-}:" in
  *":${BIN_DIR}:"*) ;;
  *)
    c_yellow "Note: ${BIN_DIR} isn't on your PATH yet. Add this to your shell rc file:"
    echo "  export PATH=\"\$HOME/.local/bin:\$PATH\""
    ;;
esac

echo "Launch Lemonyde with: lemonyde"
echo "…or find it in your app menu."
