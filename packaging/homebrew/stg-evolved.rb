# Development snapshot for local formula testing; not a published release.
class StgEvolved < Formula
  desc "Live SNMP interface traffic grapher"
  homepage "https://github.com/devious507/STG-Evolved"
  url "https://github.com/devious507/STG-Evolved/archive/414536edc74e091a6cf2a6ba2a5e48c33522fb99.tar.gz"
  sha256 "55cba0ea03779961b8770f7b55625db86a344d29d5a7828abdaacb4580104f03"
  version "0.0.0.1"
  license "GPL-3.0-or-later"

  depends_on "cmake" => :build
  depends_on "ninja" => :build
  depends_on "net-snmp"
  depends_on "openssl@4"
  depends_on "qtbase"
  depends_on :macos
  depends_on arch: :arm64

  def install
    system "cmake", "-S", ".", "-B", "build", "-G", "Ninja",
           "-DCMAKE_BUILD_TYPE=Release",
           "-DCMAKE_PREFIX_PATH=#{Formula["qtbase"].opt_prefix}",
           "-DNETSNMP_ROOT=#{Formula["net-snmp"].opt_prefix}",
           "-DOPENSSL_ROOT_DIR=#{Formula["openssl@4"].opt_prefix}"
    system "cmake", "--build", "build", "--target", "stg_evolved"
    bin.install "build/stg_evolved"
    pkgshare.install "LICENSE"
  end

  test do
    assert_match "Usage: stg_evolved", shell_output("#{bin}/stg_evolved --help")
  end
end
