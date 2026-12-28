set -e
P=$HOME/mesa-26.2.4
sudo apt-get install -y python3-venv ninja-build pkg-config gcc g++ bison flex curl xz-utils glslang-tools python3-mako python3-yaml python3-packaging libelf-dev libexpat1-dev zlib1g-dev libzstd-dev libudev-dev libpciaccess-dev libwayland-dev libwayland-egl-backend-dev wayland-protocols libx11-dev libxext-dev libxrandr-dev libx11-xcb-dev libxcb1-dev libxcb-dri3-dev libxcb-present-dev libxcb-sync-dev libxcb-randr0-dev libxcb-shm0-dev libxcb-xfixes0-dev libxcb-keysyms1-dev libxshmfence-dev 
mkdir -p $P/src && cd $P/src
python3 -m venv --system-site-packages venv && venv/bin/pip -q install 'meson>=1.4'
U=http://archive.ubuntu.com/ubuntu/pool/main
curl -fsSO $U/libd/libdrm/libdrm_2.4.134.orig.tar.xz; curl -fsSO $U/m/mesa/mesa_26.2.4.orig.tar.xz
mkdir -p drm mesa; tar xf libdrm_*.xz -C drm --strip-components=1; tar xf mesa_*.xz -C mesa --strip-components=1
venv/bin/meson setup bd drm --prefix=$P --libdir=lib --buildtype=release -Dtests=false -Dman-pages=disabled -Dintel=disabled -Dnouveau=disabled -Dvmwgfx=disabled
ninja -C bd install
export PKG_CONFIG_PATH=$P/lib/pkgconfig
venv/bin/meson setup bm mesa --prefix=$P --libdir=lib --buildtype=release -Db_ndebug=true -Dvulkan-drivers=amd -Dgallium-drivers= -Dplatforms=x11,wayland -Dllvm=disabled -Dopengl=false -Dgles1=disabled -Dgles2=disabled -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dvideo-codecs= -Dc_link_args=-Wl,-rpath,$P/lib -Dcpp_link_args=-Wl,-rpath,$P/lib
ninja -C bm install
