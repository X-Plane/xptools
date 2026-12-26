/*
 *  curl_http.cpp
 *  design
 *
 *  Created by bsupnik on 5/21/13.
 *  Copyright 2013 Laminar Research. All rights reserved.
 *
 */

#include "XDefs.h"
#include "curl_http.h"

#if HAS_GATEWAY

#include "curl/curl.h"
#include "AssertUtils.h"
#if !IBM
#include <pthread.h>
#endif
#include <errno.h>

int atomic_load(volatile int * a) { return *a; }
void atomic_store(volatile int * a, int v) { *a = v; }




static volatile int s_stall_seconds = 30, s_answer_seconds = 180, s_connect_seconds = 60;

void	curl_http_get_file::set_timeouts(int stall_seconds, int answer_seconds, int connect_seconds)
{
	atomic_store(&s_stall_seconds, stall_seconds);
	atomic_store(&s_answer_seconds, answer_seconds);
	atomic_store(&s_connect_seconds, connect_seconds);
}

void	UTL_http_encode_url(string& io_url)
{
	string::size_type p;
	while((p=io_url.find(' ')) != io_url.npos)
		io_url.replace(p,1,"%20");
}


curl_http_get_file::curl_http_get_file(
							const string&			inURL,
							const string&			outDestFile) :
	m_progress(-1),
	m_status(in_progress),
	m_halt(0),
	m_dest_path(outDestFile),
	m_url(inURL),
	m_dest_buffer(NULL),
	m_errcode(0),
	m_last_dl_amount(0.0)
{
	UTL_http_encode_url(m_url);

	DebugAssert(inURL.size() > 7);
	DebugAssert(
		strncmp(inURL.c_str(),"http://",7) == 0 ||
		strncmp(inURL.c_str(),"https://",8) == 0);
	
	#if IBM
	m_thread = CreateThread(NULL,0,thread_proc,this,0,NULL);
	#else
	pthread_create(&m_thread, NULL, thread_proc, this);
	#endif

}

curl_http_get_file::curl_http_get_file(
							const string&			inURL,
							vector<char>*		outDestBuffer) :
	m_progress(-1),
	m_status(in_progress),
	m_halt(0),
	m_url(inURL),
	m_dest_buffer(outDestBuffer),
	m_errcode(0),
	m_last_dl_amount(0.0)
{
	UTL_http_encode_url(m_url);

	DebugAssert(inURL.size() > 7);
	DebugAssert(
		strncmp(inURL.c_str(),"http://",7) == 0 ||
		strncmp(inURL.c_str(),"https://",8) == 0);
	
	#if IBM
	m_thread = CreateThread(NULL,0,thread_proc,this,0,NULL);
	#else
	pthread_create(&m_thread, NULL, thread_proc, this);
	#endif

}
curl_http_get_file::curl_http_get_file(
							const string&			inURL,
							const string *			post_data,
							const string *			put_data,
							vector<char>*			outBuffer,
							bool					inDirect) :
	m_progress(-1),
	m_status(in_progress),
	m_halt(0),
	m_url(inURL),
	m_post(post_data ? *post_data : string()),
	m_put(put_data ? *put_data : string()),
	m_direct(inDirect),
	m_is_put(!m_put.empty()),
	m_dest_buffer(outBuffer),
	m_errcode(0),
	m_last_dl_amount(0.0)
{
	UTL_http_encode_url(m_url);

	DebugAssert(inURL.size() > 7);
	DebugAssert(
		strncmp(inURL.c_str(),"http://",7) == 0 ||
		strncmp(inURL.c_str(),"https://",8) == 0);
	 
	#if IBM
	m_thread = CreateThread(NULL,0,thread_proc,this,0,NULL);
	#else
	pthread_create(&m_thread, NULL, thread_proc, this);
	#endif
}

				
curl_http_get_file::~curl_http_get_file()
{
	atomic_store(&m_halt,1);

	#if IBM
	WaitForSingleObject(m_thread,INFINITE);
	CloseHandle(m_thread);
	#else
	void * ret;
	pthread_join(m_thread, &ret);
	#endif
}
	
float		curl_http_get_file::get_progress(void)
{
	return m_progress;
}

bool	curl_http_get_file::is_done(void)
{
	return atomic_load(&m_status) != in_progress;
}

bool	curl_http_get_file::is_ok(void)
{
	DebugAssert(m_status != in_progress);
	return atomic_load(&m_status) == done_OK;
}

bool	curl_http_get_file::is_net_fail(void)
{
	DebugAssert(m_status == done_error);
	return UTL_http_is_error_bad_net(m_errcode);
}

int	curl_http_get_file::get_error(void)
{
	DebugAssert(m_status == done_error);
	return m_errcode;
}

void	curl_http_get_file::get_error_data(vector<char>& out_data)
{
	DebugAssert(m_status == done_error);
	swap(out_data, m_dl_buffer);
}

bool	curl_http_get_file::is_nothing_sent(void)
{
	DebugAssert(m_status == done_error);
	return !m_is_sending;
}

bool	curl_http_get_file::is_redirected(void)
{
	DebugAssert(m_status == done_error);
	return m_is_redirected;
}

const string&	curl_http_get_file::get_url() const
{
	return m_url;
}

size_t		curl_http_get_file::read_cb(void *contents, size_t size, size_t nmemb, void *userp)
{
	curl_http_get_file * me = (curl_http_get_file *) userp;
	size_t want = size * nmemb;
	size_t ret = min(want,me->m_put.size());
	
	memcpy(contents, &me->m_put[0], ret);
	
	me->m_put.erase(me->m_put.begin(), me->m_put.begin()+ret);
	me->m_is_sending = true;
	
	return ret / size;
}
		
size_t		curl_http_get_file::write_cb(void *contents, size_t size, size_t nmemb, void *userp)
{
	curl_http_get_file * me = (curl_http_get_file *) userp;

	size_t bytes = nmemb * size;
	char * char_data = (char *) contents;

	// This is a relatively inefficeint way to realloc our vector - the STL vector will typically
	// use log growht (e.g. double the vector each time).  But our progress function will also 
	// reserve capacity.  Typically this gets hit once because the start of the data comes in the same
	// burst as the end of headers, so CURL asks us to save this first, THEN issues a prog report.
	me->m_dl_buffer.insert(me->m_dl_buffer.end(), char_data, char_data + bytes);
	me->m_last_data_time = time(NULL);
	
	return bytes;
}

int			curl_http_get_file::progress_cb(void* ptr, double TotalToDownload, double NowDownloaded, double TotalToUpload, double NowUploaded)
{
	curl_http_get_file * me = (curl_http_get_file *) ptr;

	if(atomic_load(&me->m_halt))
		return 1;

	time_t now = time(NULL);

	// Once all is sent, the server may need a while for its answer. Giving up too early is worse than waiting: it may have the upload already.
	const bool all_sent = me->m_is_put && me->m_put.empty();

	if(NowDownloaded > me->m_last_dl_amount || NowUploaded > me->m_last_ul_amount)
	{
		me->m_last_dl_amount = NowDownloaded;
		me->m_last_ul_amount = NowUploaded;
		me->m_last_data_time = now;
	}
	else if(now - me->m_last_data_time > atomic_load(all_sent ? &s_answer_seconds : &s_stall_seconds))
	{
		return 1;
	}
	if(TotalToDownload > 0.0)
	{
		// If we have a total, reserve AT LEAST that much to avoid thrashing vector needlessly.
		size_t bytes = TotalToDownload;
		if(me->m_dl_buffer.capacity() < bytes)
			me->m_dl_buffer.reserve(bytes);
	
		double prog = NowDownloaded * 100.0 / TotalToDownload;
		int intp = prog;
		me->m_progress = intp;
	}	
	else   // gzipped transfers dont know the total transfer size ahead of time, so we report in kB, as a *negative* number
		me->m_progress = (int) -NowDownloaded / 1024.0;

	return 0;
}

#if IBM
DWORD WINAPI
#else
void *
#endif
curl_http_get_file::thread_proc(void * param)
{
	curl_http_get_file * me = (curl_http_get_file *) param;

	struct  curl_slist * chunk = NULL;	

	me->m_last_data_time = time(NULL);
	
	CURL *	curl = curl_easy_init();

	curl_easy_setopt(curl, CURLOPT_URL, me->m_url.c_str());
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, true);	// Required because we do a redirect to protect against URL/Server changes breaking URLs
	if(me->m_direct)
	{
		curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
		curl_easy_setopt(curl, CURLOPT_PROXY, "");			// not null: that is a proxy from the environment, also for this computer
	}
	curl_easy_setopt(curl, CURLOPT_REFERER, "https://developer.x-plane.com/tools/worldeditor/");

	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, param);
		
	curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, progress_cb);	
	curl_easy_setopt(curl, CURLOPT_PROGRESSDATA, param);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0);
	
	curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");  // empty string is expanded into all methods supported by this version of curl.
#if WED
	LOG_MSG("I/CURL setting up download\n");
	fflush(gLogFile);
	curl_easy_setopt(curl, CURLOPT_STDERR, gLogFile);
#include "WED_Version.h"
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "WorldEditor/" WED_VERSION_STRING_SHORT );  // OSM tile server requires a referer string
#endif
#if 1 // DEV	
	curl_easy_setopt(curl, CURLOPT_VERBOSE, 1);
#endif	
//	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, (long) atomic_load(&s_connect_seconds));	// curl doesn't call progress_cb while it connects

	if(!me->m_post.empty())
		curl_easy_setopt(curl, CURLOPT_POSTFIELDS, me->m_post.c_str());
	
	if(!me->m_put.empty())
	{
		chunk = curl_slist_append(chunk, "Content-Type: application/json");
		
		curl_easy_setopt(curl, CURLOPT_HTTPHEADER, chunk);	
		curl_easy_setopt(curl, CURLOPT_UPLOAD, 1);
		curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_cb);
		curl_easy_setopt(curl, CURLOPT_READDATA, param);
		curl_easy_setopt(curl, CURLOPT_INFILESIZE, me->m_put.size());
		curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, (long) atomic_load(&s_stall_seconds));
	}
	
	CURLcode res = curl_easy_perform(curl);

#if WED
	LOG_MSG("I/CURL perform() done, CURLcode %d\n", res);
	fflush(gLogFile);
#endif
	
	// A note on thread safety: we need to ensure that writes to memory of our error code or data go out BEFORE
	// we flip the bit to say we are done.  So we use
	// A bit of a hack: if the callback kills us, just call it a time-out - it either means the host thread lost 
	// patience or we timed out.
	if(res == CURLE_ABORTED_BY_CALLBACK)
		res = CURLE_OPERATION_TIMEDOUT;

	if(res != CURLE_OK)
	{
		me->m_errcode = res;
		atomic_store(&me->m_status, done_error);
	}
	else
	{
		long http_code = 0;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
		long redirects = 0;
		curl_easy_getinfo(curl, CURLINFO_REDIRECT_COUNT, &redirects);
		me->m_is_redirected = redirects > 0;
		
		if(http_code != 200)
		{
			DebugAssert(http_code != 0);
			
			me->m_errcode = http_code;
			atomic_store(&me->m_status, done_error);
		}
		else
		{
			if(me->m_dest_buffer)
			{
				me->m_dest_buffer->swap(me->m_dl_buffer);
				atomic_store(&me->m_status, done_OK);
			}
			else
			{
				FILE * fi = fopen(me->m_dest_path.c_str(),"wb");
				if(fi == NULL)
				{
					me->m_errcode = errno;
				} 
				else
				{
					size_t ws = fwrite(&me->m_dl_buffer[0], 0, me->m_dl_buffer.size(), fi);
					if(ws != me->m_dl_buffer.size())
					{
						me->m_errcode = ferror(fi);
					}
					fclose(fi);
				}
				atomic_store(&me->m_status, me->m_errcode == 0 ? done_OK : done_error);
			
			}
		}
	}

	/* always cleanup */ 
	if(chunk)
		curl_slist_free_all(chunk);
	curl_easy_cleanup(curl);

	return NULL;
}

bool	UTL_http_is_error_bad_net(int err)
{
	// This is a short list of things that might indicate a net connectivity problem.
	if(err == CURLE_OPERATION_TIMEDOUT)		return true;
	if(err == CURLE_PARTIAL_FILE)			return true;	// We get these if we don't get a complete transfer - maybe someone hung up
	if(err == CURLE_GOT_NOTHING)			return true;	// due to flakey internet?
	if(err == CURLE_COULDNT_RESOLVE_PROXY)	return true;	// Maybe we can't even connect due to this
	if(err == CURLE_COULDNT_RESOLVE_HOST)	return true;	// range of problems...maybe no net route to server.
	if(err == CURLE_COULDNT_CONNECT)		return true;
											return false;
}

#endif /* HAS_GATEWAY */
