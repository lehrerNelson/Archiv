class Archiv < Formula
  desc "Touch em C com uniao, poema, Tora e cipher convergente"
  homepage "https://github.com/lehrerNelson/Archiv"
  license "MIT"
  head "https://github.com/lehrerNelson/Archiv.git", branch: "main"

  def install
    system "cc", "-std=c11", "-O2", "-Wall", "-Wextra", "-o", "archiv", "archiv.c"
    bin.install "archiv"
    doc.install "README.md", "LICENSE"
  end

  test do
    assert_match "archiv", shell_output("#{bin}/archiv --version")
    assert_match "Via Lactea", shell_output("#{bin}/archiv -P")
  end
end
