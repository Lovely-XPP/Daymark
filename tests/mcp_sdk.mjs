import { Client } from "@modelcontextprotocol/sdk/client/index.js"
import { StdioClientTransport } from "@modelcontextprotocol/sdk/client/stdio.js"
import assert from "node:assert/strict"

const [directory, command] = process.argv.slice(2)
assert(directory && command)
const transport = new StdioClientTransport({
    command, args: ["--allow-write"], env: {...process.env, DAYMARK_TEST_DIRECTORY:directory}
})
const client = new Client({name:"daymark-test", version:"1"})
try {
    await client.connect(transport)
    assert.equal((await client.listTools()).tools.length, 9)
    const call = async (name, args = {}) => {
        const reply = await client.callTool({name, arguments:args})
        assert(!reply.isError, JSON.stringify(reply))
        return reply.structuredContent
    }
    const task = await call("create_task", {title:"SDK 互通测试"})
    const result = await call("log_progress", {taskId:task.id, progress:45, progressNote:"已完成 stdio 检查"})
    assert.equal(result.progress, 45)
    assert.equal((await call("list_tasks", {today:true})).items[0].title, "SDK 互通测试")
    assert((await call("generate_report", {period:"daily"})).text.includes("已完成 stdio 检查"))
    console.log("SDK handshake, discovery, write, query and report passed")
} finally {
    await client.close()
}
