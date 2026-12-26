Name:           archiv
Version:        1.3
Release:        1%{?dist}
Summary:        touch em C com -u, -iP e criptografia

License:        MIT
URL:            https://github.com/lehrerNelson/Archiv
Source0:        %{url}/archive/refs/tags/v%{version}/Archiv-%{version}.tar.gz
BuildRequires:  gcc
BuildRequires:  make

%description
Cria arquivos e atualiza horarios, une documentos com -u, insere ou
imprime Via Lactea, de Olavo Bilac, com -iP e cifra arquivos.

%prep
%autosetup -n Archiv-%{version}

%build
%make_build PREFIX=/usr

%check
make check

%install
%make_install PREFIX=/usr

%files
%{_bindir}/archiv
%license LICENSE
%{_datadir}/doc/archiv/README.md
%{_datadir}/doc/archiv/LICENSE

%changelog
* Sat Dec 26 2026 Nelson <almeida.junior.nelson@escola.pr.gov.br> - 1.3-1
- Empacotamento inicial para RPM/Fedora.
