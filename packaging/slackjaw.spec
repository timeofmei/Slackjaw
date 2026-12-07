%global debug_package %{nil}

Name:           slackjaw
Version:        0.1.0
Release:        2%{?dist}
Summary:        Translate selected text on KDE Wayland
License:        Unspecified
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.21
BuildRequires:  desktop-file-utils
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  qt6-qtbase-devel >= 6.4

Requires:       ca-certificates
Requires:       hicolor-icon-theme
Requires:       qt6-qtwayland
Requires:       xdg-desktop-portal
Requires:       xdg-desktop-portal-kde

%description
Slackjaw reads selected text on KDE Wayland and can translate it with DeepSeek.
Press Alt+Shift+E to open the selection and translate it with a saved API key.

%prep
%autosetup

%build
cmake -S . -B _build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{_prefix}
cmake --build _build %{?_smp_mflags}

%install
DESTDIR="%{buildroot}" cmake --install _build
desktop-file-validate "%{buildroot}%{_datadir}/applications/com.timeofmei.slackjaw.desktop"

%files
%doc README.md
%{_bindir}/slackjaw
%{_datadir}/applications/com.timeofmei.slackjaw.desktop
%{_datadir}/icons/hicolor/*/apps/com.timeofmei.slackjaw.*
