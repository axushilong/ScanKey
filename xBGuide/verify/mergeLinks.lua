-- 合并 5 篇文档时为跨文档链接换成页内锚点
local map = {
  ["01-quickStart.md"] = "#doc1",
  ["02-principle.md"]  = "#doc2",
  ["03-lineByLine.md"] = "#doc3",
  ["04-examples.md"]   = "#doc4",
  ["05-stepByStep.md"] = "#doc5",
}

function Link(el)
  local url = el.target
  local file, frag = url:match("^([^#]+)#(.+)$")
  if not file then
    file = url
    frag = nil
  end
  local base = map[file]
  if base then
    if frag then
      el.target = "#" .. frag
    else
      el.target = base
    end
  end
  return el
end
