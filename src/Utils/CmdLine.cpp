#include "CmdLine.h"
#include "AssertUtils.h"

static CmdLine::storage_type parse_unix_style(int argc, char const * const argv[]);
static void test();

CmdLine::CmdLine(int argc, char const * const * argv) : m_options(parse_unix_style(argc, argv))
{
	#if DEV
		test();
	#endif
}

bool CmdLine::has_option(const string & option) const
{
	return m_options.count(option) > 0;
}

string CmdLine::get_value(const string & option) const
{
	const auto found = m_options.find(option);
	return found == m_options.end() ? "" : found->second;
}


static CmdLine::storage_type parse_unix_style(int argc, char const * const * argv)
{
	CmdLine::storage_type out;
	for(int n = 1; n < argc; ++n)
	{
		const char * en = argv[n] + strlen(argv[n]);
		const char * eq = strchr(argv[n], '=');
		if(eq == NULL)
			eq = en;

		const string arg(argv[n], eq);
		if(!arg.empty())
		{
			if(eq && eq != en)
				eq++;
			
			string val(eq, en);
			if(val[0] == '"' && val[val.size() - 1] == '"') // If we got a quoted string from the CLI...
			{
				val = val.substr(1, val.size() - 2); // nuke the first and last chars
			}
			out.insert(make_pair(arg, val));
		}
	}
	return out;
}

#if DEV
static void dump_options_map(const CmdLine::storage_type &m, const char * label=nullptr)
{
	if(label)
		printf("%s:\n", label);
	for(auto & kv : m)
	{
		if(kv.second.empty())
		{
			printf("  %s\n", kv.first.c_str());
		}
		else
		{
			printf("  %s => %s\n", kv.first.c_str(), kv.second.c_str());
		}
	}
}

struct test_case
{
	vector<const char *> args;
	CmdLine::storage_type expected;
	
	bool test_passes() const
	{
		const auto output = parse_unix_style(args.size(), args.data());
		if(output != expected)
		{
			printf("Test case failed\n");
			dump_options_map(output, "Output");
			dump_options_map(expected, "Expected output");
			return false;
		}
		return true;
	}
};

static void test()
{
	const vector<test_case> test_cases = {
		{{}, {}}, // empty case
		// Handle both simple flags and options with values
		{{"app.sh", "--foo", "--bar=baz"},     {{"--foo", ""}, {"--bar", "baz"}} },
		// Quotes get stripped
		{{"app.sh", "--foo", "--bar=\"baz\""}, {{"--foo", ""}, {"--bar", "baz"}} },
		// Handle spaces in quoted strings
		{{"app.sh", "--foo=\"val with spaces\"", "--bar=baz", "--bang"}, {{"--foo", "val with spaces"}, {"--bar", "baz"}, {"--bang", ""}} },
		// Preserves case
		{{"app.sh", "--aBc=DeF", "--gHi=\"JkL mNo\"", "--pQr"}, {{"--aBc", "DeF"}, {"--gHi", "JkL mNo"}, {"--pQr", ""}} },
		// Short options
		{{"app.sh", "-a", "-b", "-c=\"has spaces\""}, {{"-a", ""}, {"-b", ""}, {"-c", "has spaces"}} },
		
		// Absolutely requires an = to associate parameters.
		// This is a crummy limitation, and one we should fix eventually, but I put it here mostly to document it.
		// TODO: Support --key value instead of only --key=value
		{{"app.sh", "-a", "b", "-c=\"has spaces\""}, {{"-a", ""}, {"b", ""}, {"-c", "has spaces"}} },
	};
	const bool tests_passed = std::all_of(test_cases.begin(), test_cases.end(), [](const test_case & tc) { return tc.test_passes(); });
	DebugAssert(tests_passed);
}
#endif // DEV

